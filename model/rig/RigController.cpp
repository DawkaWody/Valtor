#include "model/rig/RigController.h"

#include "engine/units/UnitRegistry.h"
#include "engine/units/utility/PathMixUnit.h"
#include "model/library/Utf8Path.h"
#include "model/rig/SlotSettings.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace valtor::model {

using engine::Place;

namespace {

/// The mix of a path is always on, whatever a damaged file says.
UnitState withoutSwitch(UnitState mix) {
    mix.isBypassed = false;
    for (auto& [scene, settings] : mix.laterScenes) {
        settings.isBypassed = false;
    }
    mix.automation.erase(UnitState::switchId);
    return mix;
}

/// Returns nothing for an unknown unit.
std::shared_ptr<engine::UnitSlot> makeSlot(
    std::string_view unitId,
    const std::filesystem::path& file,
    std::shared_ptr<const engine::SceneSelection> selection,
    bool& wasFileLoaded
) {
    auto unit = engine::createUnit(unitId);
    if (unit == nullptr) {
        return nullptr;
    }
    auto slot = std::make_shared<engine::UnitSlot>(std::move(unit), std::move(selection));
    wasFileLoaded = !file.empty() && slot->loadFile(file);
    return slot;
}

} // namespace

RigController::RigController(engine::RigPlayer& rigPlayer)
    : player(rigPlayer) {}

void RigController::prepare(const engine::ProcessSpec& spec) {
    const std::scoped_lock lock{mutex};
    currentSpec = spec;
    forEachUnit(entries, [&spec](const Entry& entry) { entry.slot->prepare(spec); });
    modulatorBank->prepare(spec.sampleRate);
    publish();
    player.prepare(spec.sampleRate);
}

void RigController::restart() {
    const std::scoped_lock lock{mutex};
    const auto spec = currentSpec;
    if (spec) {
        forEachUnit(entries, [](const Entry& entry) { entry.slot->restart(); });
        modulatorBank->prepare(spec->sampleRate);
        publish();
        player.prepare(spec->sampleRate);
    }
}

std::optional<InstanceId> RigController::addUnit(std::string_view unitId, const Place& place) {
    const std::scoped_lock lock{mutex};
    auto* series = entries.seriesAt(place);
    if (series == nullptr) {
        return std::nullopt;
    }
    auto entry = makeEntry({.unitId = std::string{unitId}, .parameters = {}, .file = {}});
    if (!entry) {
        return std::nullopt;
    }
    const auto id = entry->instanceId;
    const auto index = std::clamp(place.index, 0, static_cast<int>(series->size()));
    series->insert(series->begin() + index, std::move(*entry));
    publish();
    return id;
}

std::optional<InstanceId> RigController::addUnit(const UnitState& state, const Place& place) {
    const std::scoped_lock lock{mutex};
    auto* series = entries.seriesAt(place);
    auto entry = series != nullptr ? makeEntry(state) : std::nullopt;
    if (!entry) {
        return std::nullopt;
    }
    const auto id = entry->instanceId;
    const auto index = std::clamp(place.index, 0, static_cast<int>(series->size()));
    series->insert(series->begin() + index, std::move(*entry));
    publish();
    return id;
}

void RigController::removeUnit(InstanceId id) {
    const std::scoped_lock lock{mutex};
    if (const auto place = placeOf(id)) {
        auto& series = *entries.seriesAt(*place);
        series.erase(series.begin() + place->index);
        publish();
    } else if (removePath(id)) {
        publish();
    }
}

bool RigController::removePath(InstanceId mixId) {
    for (std::size_t i = 0; i < entries.splits.size(); ++i) {
        auto& split = entries.splits[i];
        const auto removed =
            std::ranges::find_if(split.paths, [mixId](const engine::ParallelPath<Entry>& path) {
                return path.mix.instanceId == mixId;
            });
        if (removed == split.paths.end()) {
            continue;
        }
        auto& before = *entries.seriesAt({0, static_cast<int>(i)});
        const auto& kept = removed == split.paths.begin() ? split.paths[1] : split.paths[0];
        std::ranges::copy(kept.units, std::back_inserter(before));
        std::ranges::copy(split.after, std::back_inserter(before));
        entries.splits.erase(entries.splits.begin() + static_cast<std::ptrdiff_t>(i));
        return true;
    }
    return false;
}

void RigController::moveUnit(InstanceId id, const Place& place) {
    const std::scoped_lock lock{mutex};
    const auto from = placeOf(id);
    auto* target = entries.seriesAt(place);
    if (!from || target == nullptr) {
        return;
    }
    auto& source = *entries.seriesAt(*from);
    auto entry = source[static_cast<std::size_t>(from->index)];
    source.erase(source.begin() + from->index);
    const int index = std::clamp(place.index, 0, static_cast<int>(target->size()));
    target->insert(target->begin() + index, std::move(entry));
    if (!place.isInSameSeriesAs(*from) || index != from->index) {
        publish();
    }
}

std::optional<InstanceId> RigController::addSplit(std::optional<InstanceId> unit) {
    const std::scoped_lock lock{mutex};
    Place place{0, static_cast<int>(entries.splits.size())};
    engine::Split<Entry> split;
    if (unit) {
        const auto found = placeOf(*unit);
        if (!found || found->path) {
            return std::nullopt;
        }
        place = *found;
        auto& series = *entries.seriesAt(place);
        const auto first = series.begin() + place.index;
        split.paths[0].units.push_back(*first);
        split.after.assign(first + 1, series.end());
        series.erase(first, series.end());
    }
    for (int path = 0; path < engine::numParallelPaths; ++path) {
        split.paths[static_cast<std::size_t>(path)].mix = makePathMix({}, path);
    }
    const auto secondMix = split.paths[1].mix.instanceId;
    entries.splits.insert(entries.splits.begin() + place.split, std::move(split));
    publish();
    return secondMix;
}

void RigController::setParameter(InstanceId id, int index, float value) {
    const std::scoped_lock lock{mutex};
    if (const auto* entry = find(id)) {
        entry->slot->setParameter(index, value);
    }
}

void RigController::setBypassed(InstanceId id, bool shouldBeBypassed) {
    const std::scoped_lock lock{mutex};
    if (const auto* entry = find(id); entry != nullptr && !entry->isPathMix) {
        entry->slot->setBypassed(shouldBeBypassed);
    }
}

void RigController::applyChanges(int scene, std::span<const ControlChange> changes) {
    const std::scoped_lock lock{mutex};
    for (const auto& change : changes) {
        const auto* entry = find(change.unit);
        if (!isControl(entry, change.control) ||
            entry->slot->automationSlot(change.control) != engine::noAutomationSlot) {
            continue;
        }
        auto& slot = *entry->slot;
        if (change.control == slot.switchIndex()) {
            const float current = slot.isBypassedIn(scene) ? 0.0F : 1.0F;
            if (current == change.before) {
                slot.setBypassedIn(scene, change.after == 0.0F);
            }
        } else if (slot.parameterIn(scene, change.control) == change.before) {
            slot.setParameterIn(scene, change.control, change.after);
        }
    }
}

SceneList RigController::scenes() const {
    const std::scoped_lock lock{mutex};
    return currentScenes();
}

SceneList RigController::currentScenes() const {
    SceneList scenes;
    for (int scene = 0; scene < engine::numScenes; ++scene) {
        if (selection->isUsed(scene)) {
            const auto position = static_cast<std::size_t>(scene);
            scenes.names[position] = sceneNames[position];
        }
    }
    const int selected = selection->selected();
    // The DAW may have selected a scene in the moment when undo emptied it.
    scenes.selected = scenes.isUsed(selected) ? selected : 0;
    return scenes;
}

bool RigController::selectScene(int scene) {
    const std::scoped_lock lock{mutex};
    if (scene < 0 || scene >= engine::numScenes) {
        return false;
    }
    const bool wasEmpty = !selection->isUsed(scene);
    if (wasEmpty) {
        copyPlayingSceneTo(scene);
    }
    selection->select(scene);
    return wasEmpty;
}

void RigController::copySceneTo(int destination) {
    const std::scoped_lock lock{mutex};
    if (destination >= 0 && destination < engine::numScenes) {
        copyPlayingSceneTo(destination);
    }
}

void RigController::copyPlayingSceneTo(int destination) {
    const int source = selection->selected(); // Read once, because the DAW may switch.
    forEachUnit(entries, [source, destination](const Entry& entry) {
        entry.slot->copyScene(source, destination);
    });
    if (!selection->isUsed(destination)) {
        sceneNames[static_cast<std::size_t>(destination)].clear();
        selection->setUsed(destination, true);
    }
}

void RigController::renameScene(int scene, std::string_view name) {
    const std::scoped_lock lock{mutex};
    if (selection->isUsed(scene)) {
        sceneNames[static_cast<std::size_t>(scene)] = cleanSceneName(name);
    }
}

void RigController::applyScenes(const SceneList& scenes) {
    for (int scene = 0; scene < engine::numScenes; ++scene) {
        const auto position = static_cast<std::size_t>(scene);
        sceneNames[position] = cleanSceneName(scenes.names[position].value_or(""));
        if (scenes.isUsed(scene)) {
            selection->setUsed(scene, true);
        }
    }
    if (!selection->select(scenes.selected)) {
        selection->select(0);
    }
    for (int scene = 1; scene < engine::numScenes; ++scene) {
        if (!scenes.isUsed(scene)) {
            selection->setUsed(scene, false);
        }
    }
}

bool RigController::isControl(const Entry* entry, int index) {
    if (entry == nullptr || index < 0) {
        return false;
    }
    const int switchIndex = entry->slot->switchIndex();
    return index < switchIndex || (index == switchIndex && !entry->isPathMix);
}

std::optional<int> RigController::assignAutomation(InstanceId id, int index) {
    const std::scoped_lock lock{mutex};
    const auto* entry = find(id);
    if (!isControl(entry, index)) {
        return std::nullopt;
    }
    if (const int current = entry->slot->automationSlot(index);
        current != engine::noAutomationSlot) {
        return current;
    }
    std::set<int> used;
    forEachUnit(entries, [&used](const Entry& other) {
        for (int i = 0; i <= other.slot->switchIndex(); ++i) {
            used.insert(other.slot->automationSlot(i));
        }
    });
    for (int slot = 0; slot < engine::numAutomationSlots; ++slot) {
        if (!used.contains(slot)) {
            entry->slot->setAutomationSlot(index, slot);
            ++revision;
            return slot;
        }
    }
    return std::nullopt;
}

void RigController::clearAutomation(InstanceId id, int index) {
    const std::scoped_lock lock{mutex};
    if (const auto* entry = find(id); isControl(entry, index)) {
        entry->slot->setAutomationSlot(index, engine::noAutomationSlot);
        ++revision;
    }
}

bool RigController::loadFile(InstanceId id, const std::filesystem::path& file) {
    const std::scoped_lock lock{mutex};
    auto* entry = find(id);
    if (entry == nullptr) {
        return false;
    }
    bool wasFileLoaded = false;
    auto slot = makeSlot(entry->slot->description().id, file, selection, wasFileLoaded);
    lastLoadProblem = wasFileLoaded ? engine::FileProblem::none : slot->fileProblem();
    if (!wasFileLoaded) {
        return false;
    }
    entry->file = toUtf8(file);
    replaceSlot(*entry, std::move(slot));
    return true;
}

engine::FileProblem RigController::loadProblem() const {
    const std::scoped_lock lock{mutex};
    return lastLoadProblem;
}

void RigController::clearFile(InstanceId id) {
    const std::scoped_lock lock{mutex};
    auto* entry = find(id);
    if (entry == nullptr || entry->file.empty()) {
        return;
    }
    entry->file.clear();
    auto unit = engine::createUnit(entry->slot->description().id);
    replaceSlot(*entry, std::make_shared<engine::UnitSlot>(std::move(unit), selection));
}

UnitInfo
RigController::infoFor(const Entry& entry, const engine::ModulatorValues& modulatorValues) {
    UnitInfo info{
        .instanceId = entry.instanceId,
        .description = &entry.slot->description(),
        .isPathMix = entry.isPathMix,
        .isBypassed = entry.slot->isBypassed(),
        .parameters = {},
        .file = entry.file,
        .isFileMissing = entry.isFileMissing,
        .automationSlots = {},
        .fileProblem = entry.isFileMissing ? entry.slot->fileProblem() : engine::FileProblem::none,
        .capturedGear = entry.slot->capturedGear(),
        .modulation = modulationOf(*entry.slot, modulatorValues),
    };
    for (int i = 0; i < entry.slot->switchIndex(); ++i) {
        info.parameters.push_back(entry.slot->parameter(i));
    }
    for (int i = 0; i <= entry.slot->switchIndex(); ++i) {
        info.automationSlots.push_back(entry.slot->automationSlot(i));
    }
    return info;
}

std::vector<UnitInfo> RigController::units() const {
    const std::scoped_lock lock{mutex};
    std::vector<UnitInfo> result;
    const auto values = modulatorBank->shownValues();
    forEachUnit(entries, [&](const Entry& entry) { result.push_back(infoFor(entry, values)); });
    return result;
}

engine::Routing<UnitInfo> RigController::layout() const {
    const std::scoped_lock lock{mutex};
    const auto values = modulatorBank->shownValues();
    const auto infoOf = [&values](const Entry& entry) { return infoFor(entry, values); };
    return engine::convertRouting<UnitInfo>(
        entries, infoOf, [&infoOf](const Entry& mix, int /*path*/) { return infoOf(mix); }
    );
}

float RigController::takePeak(InstanceId id) {
    const std::scoped_lock lock{mutex};
    const auto* entry = find(id);
    return entry != nullptr ? entry->slot->meter().takePeak() : 0.0F;
}

RigUnits RigController::state() const {
    return unitsOf(snapshot());
}

RigUnits RigController::unitsOf(const RigSnapshot& snapshot) {
    const auto stateOf = [](const SnapshotUnit& unit) { return unit.state; };
    RigUnits units;
    static_cast<engine::Routing<UnitState>&>(units) = engine::convertRouting<UnitState>(
        snapshot, stateOf, [&stateOf](const SnapshotUnit& mix, int /*path*/) {
            return stateOf(mix);
        }
    );
    units.scenes = snapshot.scenes;
    units.modulators = snapshot.modulators;
    return units;
}

RigSnapshot RigController::snapshot() const {
    const std::scoped_lock lock{mutex};
    RigSnapshot snapshot;
    snapshot.scenes = currentScenes();
    snapshot.modulators = modulatorsOf(*modulatorBank);
    const auto snapshotOf = [&snapshot](const Entry& entry) {
        SnapshotUnit unit{
            .instanceId = entry.instanceId, .state = settingsOf(*entry.slot, snapshot.scenes)
        };
        unit.state.file = entry.file;
        return unit;
    };
    static_cast<engine::Routing<SnapshotUnit>&>(snapshot) = engine::convertRouting<SnapshotUnit>(
        entries, snapshotOf, [&snapshotOf](const Entry& mix, int /*path*/) {
            return snapshotOf(mix);
        }
    );
    return snapshot;
}

void RigController::restore(const RigUnits& states) {
    const std::scoped_lock lock{mutex};
    selection = std::make_shared<engine::SceneSelection>();
    applyScenes(states.scenes);
    modulatorBank = std::make_shared<engine::ModulatorBank>();
    applyModulators(*modulatorBank, states.modulators);
    if (currentSpec) {
        modulatorBank->prepare(currentSpec->sampleRate);
    }
    std::set<int> usedAutomationSlots;
    TargetCounts targetCounts{};
    entries = engine::convertRouting<Entry>(
        states,
        [&](const UnitState& state) {
            auto entry = makeEntry(state);
            if (entry) {
                applyAutomation(*entry->slot, state, usedAutomationSlots);
                applyModulation(*entry->slot, state, *modulatorBank, targetCounts);
            }
            return entry;
        },
        [&](const UnitState& saved, int path) {
            const auto state = withoutSwitch(saved);
            auto entry = makePathMix(state, path);
            applyAutomation(*entry.slot, state, usedAutomationSlots);
            applyModulation(*entry.slot, state, *modulatorBank, targetCounts);
            return entry;
        }
    );
    publish();
}

void RigController::restoreSnapshot(const RigSnapshot& snapshot) {
    const std::scoped_lock lock{mutex};
    applyModulators(*modulatorBank, snapshot.modulators);
    std::set<int> usedAutomationSlots;
    TargetCounts targetCounts{};
    const auto keep = [&](const SnapshotUnit& unit) -> std::optional<Entry> {
        const auto* existing = find(unit.instanceId);
        if (existing == nullptr || existing->file != unit.state.file) {
            return std::nullopt;
        }
        applySettings(*existing->slot, unit.state);
        return *existing;
    };
    const auto finish = [&](Entry& entry, const SnapshotUnit& unit) {
        entry.instanceId = unit.instanceId;
        applyAutomation(*entry.slot, unit.state, usedAutomationSlots);
        applyModulation(*entry.slot, unit.state, *modulatorBank, targetCounts);
    };
    auto restored = engine::convertRouting<Entry>(
        snapshot,
        [&](const SnapshotUnit& unit) {
            auto entry = keep(unit);
            if (!entry) {
                entry = makeEntry(unit.state);
            }
            if (entry) {
                finish(*entry, unit);
            }
            return entry;
        },
        [&](const SnapshotUnit& mix, int path) {
            const auto existing = keep(mix);
            auto entry = existing ? *existing : makePathMix(mix.state, path);
            finish(entry, mix);
            return entry;
        }
    );

    applyScenes(snapshot.scenes); // Only now does every unit have its settings for them.
    const auto slotsBefore = slots();
    entries = std::move(restored);
    if (slots() == slotsBefore) {
        ++revision; // Only settings changed, so the sound needs no fade.
    } else {
        publish();
    }
}

RigController::Entry* RigController::find(InstanceId id) {
    Entry* match = nullptr;
    forEachUnit(entries, [id, &match](Entry& entry) {
        if (entry.instanceId == id) {
            match = &entry;
        }
    });
    return match;
}

std::optional<Place> RigController::placeOf(InstanceId id) const {
    return entries.placeOf([id](const Entry& entry) { return entry.instanceId == id; });
}

std::optional<RigController::Entry> RigController::makeEntry(const UnitState& state) {
    bool wasFileLoaded = false;
    auto slot = makeSlot(state.unitId, pathFromUtf8(state.file), selection, wasFileLoaded);
    if (slot == nullptr) {
        return std::nullopt;
    }
    Entry entry{
        .slot = std::move(slot),
        .file = state.file,
        .isFileMissing = !state.file.empty() && !wasFileLoaded,
    };
    start(entry, state);
    return entry;
}

RigController::Entry RigController::makePathMix(const UnitState& state, int path) {
    Entry entry{
        .slot = std::make_shared<engine::UnitSlot>(
            std::make_unique<engine::PathMixUnit>(path), selection
        ),
        .file = {},
        .isPathMix = true,
    };
    start(entry, state);
    return entry;
}

void RigController::start(Entry& entry, const UnitState& state) {
    entry.instanceId = nextInstanceId++;
    applySettings(*entry.slot, state);
    if (currentSpec) {
        entry.slot->prepare(*currentSpec); // Starts with these settings, without a ramp.
    }
}

void RigController::replaceSlot(Entry& entry, std::shared_ptr<engine::UnitSlot> slot) {
    copySettings(*entry.slot, *slot);
    if (currentSpec) {
        slot->prepare(*currentSpec);
    }
    entry.slot = std::move(slot);
    entry.isFileMissing = false;
    publish();
}

engine::SlotRouting RigController::slots() const {
    return engine::convertRouting<std::shared_ptr<engine::UnitSlot>>(
        entries,
        [](const Entry& entry) { return std::optional{entry.slot}; },
        [](const Entry& mix, int /*path*/) { return mix.slot; }
    );
}

void RigController::publish() {
    if (currentSpec) { // Before that, nothing could play the units.
        player.setChain(slots(), *currentSpec, selection, modulatorBank);
    }
    ++revision;
}

} // namespace valtor::model
