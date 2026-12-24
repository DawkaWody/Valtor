#include "model/rig/RigController.h"

#include "engine/units/UnitRegistry.h"
#include "model/library/Utf8Path.h"

#include <algorithm>
#include <set>

namespace valtor::model {

namespace {

int parameterIndex(const engine::UnitDescription& description, std::string_view id) {
    const auto parameters = description.parameters;
    const auto match = std::ranges::find(parameters, id, &engine::ParameterDescription::id);
    return match == parameters.end() ? -1 : static_cast<int>(match - parameters.begin());
}

std::string controlId(const engine::UnitDescription& description, std::size_t index) {
    return index < description.parameters.size() ? std::string{description.parameters[index].id}
                                                 : UnitState::switchId;
}

} // namespace

RigController::RigController(engine::RigPlayer& rigPlayer)
    : player(rigPlayer) {}

void RigController::prepare(const engine::ProcessSpec& spec) {
    const std::scoped_lock lock{mutex};
    currentSpec = spec;
    for (const auto& entry : entries) {
        entry.slot->prepare(spec);
    }
    publish();
    player.prepare(spec.sampleRate);
}

std::optional<InstanceId> RigController::addUnit(std::string_view unitId, int position) {
    const std::scoped_lock lock{mutex};
    auto entry = makeEntry({.unitId = std::string{unitId}, .parameters = {}, .file = {}});
    if (entry.slot == nullptr) {
        return std::nullopt;
    }
    const auto id = entry.instanceId;
    const auto index = std::clamp(position, 0, static_cast<int>(entries.size()));
    entries.insert(entries.begin() + index, std::move(entry));
    publish();
    return id;
}

void RigController::removeUnit(InstanceId id) {
    const std::scoped_lock lock{mutex};
    if (std::erase_if(entries, [id](const Entry& entry) { return entry.instanceId == id; }) > 0) {
        publish();
    }
}

void RigController::moveUnit(InstanceId id, int position) {
    const std::scoped_lock lock{mutex};
    const auto source = std::ranges::find(entries, id, &Entry::instanceId);
    if (source == entries.end()) {
        return;
    }
    const auto target =
        entries.begin() + std::clamp(position, 0, static_cast<int>(entries.size()) - 1);
    if (source == target) {
        return;
    }
    if (source < target) {
        std::rotate(source, source + 1, target + 1);
    } else {
        std::rotate(target, source, source + 1);
    }
    publish();
}

void RigController::setParameter(InstanceId id, int index, float value) {
    const std::scoped_lock lock{mutex};
    if (const auto* entry = find(id)) {
        entry->slot->setParameter(index, value);
    }
}

void RigController::setBypassed(InstanceId id, bool shouldBeBypassed) {
    const std::scoped_lock lock{mutex};
    if (const auto* entry = find(id)) {
        entry->slot->setBypassed(shouldBeBypassed);
    }
}

std::optional<int> RigController::assignAutomation(InstanceId id, int index) {
    const std::scoped_lock lock{mutex};
    const auto* entry = find(id);
    if (entry == nullptr || index < 0 || index > entry->slot->switchIndex()) {
        return std::nullopt;
    }
    if (const int current = entry->slot->automationSlot(index);
        current != engine::noAutomationSlot) {
        return current;
    }
    for (int slot = 0; slot < engine::numAutomationSlots; ++slot) {
        if (!isSlotUsed(entries, slot)) {
            entry->slot->setAutomationSlot(index, slot);
            ++revision;
            return slot;
        }
    }
    return std::nullopt;
}

void RigController::clearAutomation(InstanceId id, int index) {
    const std::scoped_lock lock{mutex};
    const auto* entry = find(id);
    if (entry != nullptr && index >= 0 && index <= entry->slot->switchIndex()) {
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
    auto slot = makeSlot(entry->slot->description().id, file, wasFileLoaded);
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
    bool wasFileLoaded = false;
    entry->file.clear();
    replaceSlot(*entry, makeSlot(entry->slot->description().id, {}, wasFileLoaded));
}

std::vector<UnitInfo> RigController::units() const {
    const std::scoped_lock lock{mutex};
    std::vector<UnitInfo> result;
    for (const auto& entry : entries) {
        UnitInfo info{
            .instanceId = entry.instanceId,
            .description = &entry.slot->description(),
            .isBypassed = entry.slot->isBypassed(),
            .parameters = {},
            .file = entry.file,
            .isFileMissing = entry.isFileMissing,
            .automationSlots = {},
            .fileProblem =
                entry.isFileMissing ? entry.slot->fileProblem() : engine::FileProblem::none,
            .capturedGear = entry.slot->capturedGear(),
        };
        for (int i = 0; i <= entry.slot->switchIndex(); ++i) {
            info.automationSlots.push_back(entry.slot->automationSlot(i));
        }
        for (std::size_t i = 0; i < info.description->parameters.size(); ++i) {
            info.parameters.push_back(entry.slot->parameter(static_cast<int>(i)));
        }
        result.push_back(std::move(info));
    }
    return result;
}

float RigController::takePeak(InstanceId id) {
    const std::scoped_lock lock{mutex};
    const auto* entry = find(id);
    return entry != nullptr ? entry->slot->meter().takePeak() : 0.0F;
}

std::vector<UnitState> RigController::state() const {
    std::vector<UnitState> result;
    for (auto& unit : snapshot().units) {
        result.push_back(std::move(unit.state));
    }
    return result;
}

RigSnapshot RigController::snapshot() const {
    RigSnapshot result;
    for (const auto& unit : units()) {
        UnitState state{
            .unitId = std::string{unit.description->id},
            .isBypassed = unit.isBypassed,
            .parameters = {},
            .file = unit.file,
        };
        for (std::size_t i = 0; i < unit.parameters.size(); ++i) {
            state.parameters.emplace(unit.description->parameters[i].id, unit.parameters[i]);
        }
        for (std::size_t i = 0; i < unit.automationSlots.size(); ++i) {
            if (unit.automationSlots[i] != engine::noAutomationSlot) {
                state.automation.emplace(controlId(*unit.description, i), unit.automationSlots[i]);
            }
        }
        result.units.push_back({.instanceId = unit.instanceId, .state = std::move(state)});
    }
    return result;
}

void RigController::restore(const std::vector<UnitState>& states) {
    const std::scoped_lock lock{mutex};
    std::vector<Entry> restored;
    for (const auto& state : states) {
        if (auto entry = makeEntry(state); entry.slot != nullptr) {
            restoreAutomation(*entry.slot, state, restored);
            restored.push_back(std::move(entry));
        }
    }
    entries = std::move(restored);
    publish();
}

void RigController::restoreSnapshot(const RigSnapshot& snapshot) {
    const std::scoped_lock lock{mutex};
    std::vector<Entry> restored;
    for (const auto& [id, state] : snapshot.units) {
        if (const auto* existing = find(id); existing != nullptr && existing->file == state.file) {
            applySettings(*existing->slot, state);
            restoreAutomation(*existing->slot, state, restored);
            restored.push_back(*existing);
        } else if (auto entry = makeEntry(state); entry.slot != nullptr) {
            entry.instanceId = id;
            restoreAutomation(*entry.slot, state, restored);
            restored.push_back(std::move(entry));
        }
    }
    const bool isSameChain = std::ranges::equal(restored, entries, {}, &Entry::slot, &Entry::slot);
    entries = std::move(restored);
    if (isSameChain) {
        ++revision; // Only settings changed, so the sound needs no fade.
    } else {
        publish();
    }
}

RigController::Entry* RigController::find(InstanceId id) {
    const auto match = std::ranges::find(entries, id, &Entry::instanceId);
    return match == entries.end() ? nullptr : &*match;
}

std::shared_ptr<engine::UnitSlot> RigController::makeSlot(
    std::string_view unitId, const std::filesystem::path& file, bool& wasFileLoaded
) {
    auto unit = engine::createUnit(unitId);
    if (unit == nullptr) {
        return nullptr;
    }
    auto slot = std::make_shared<engine::UnitSlot>(std::move(unit));
    wasFileLoaded = !file.empty() && slot->loadFile(file);
    return slot;
}

RigController::Entry RigController::makeEntry(const UnitState& state) {
    bool wasFileLoaded = false;
    Entry entry{
        .instanceId = nextInstanceId,
        .slot = makeSlot(state.unitId, pathFromUtf8(state.file), wasFileLoaded),
        .file = state.file,
        .isFileMissing = !state.file.empty() && !wasFileLoaded,
    };
    if (entry.slot == nullptr) {
        return entry;
    }
    ++nextInstanceId;
    applySettings(*entry.slot, state);
    if (currentSpec) {
        entry.slot->prepare(*currentSpec); // Starts with these settings, without a ramp.
    }
    return entry;
}

void RigController::applySettings(engine::UnitSlot& slot, const UnitState& state) {
    slot.setBypassed(state.isBypassed);
    for (const auto& [id, value] : state.parameters) {
        if (const int index = parameterIndex(slot.description(), id); index >= 0) {
            slot.setParameter(index, value);
        }
    }
}

bool RigController::isSlotUsed(const std::vector<Entry>& units, int automationSlot) {
    return std::ranges::any_of(units, [automationSlot](const Entry& entry) {
        for (int i = 0; i <= entry.slot->switchIndex(); ++i) {
            if (entry.slot->automationSlot(i) == automationSlot) {
                return true;
            }
        }
        return false;
    });
}

void RigController::restoreAutomation(
    engine::UnitSlot& slot, const UnitState& state, const std::vector<Entry>& others
) {
    std::set<int> used;
    for (int i = 0; i <= slot.switchIndex(); ++i) {
        const auto id = controlId(slot.description(), static_cast<std::size_t>(i));
        const auto saved = state.automation.find(id);
        const int wanted =
            saved == state.automation.end() ? engine::noAutomationSlot : saved->second;
        // A damaged file could give one slot to several knobs.
        const bool isUsable = wanted >= 0 && wanted < engine::numAutomationSlots &&
                              !isSlotUsed(others, wanted) && used.insert(wanted).second;
        slot.setAutomationSlot(i, isUsable ? wanted : engine::noAutomationSlot);
    }
}

void RigController::replaceSlot(Entry& entry, std::shared_ptr<engine::UnitSlot> slot) {
    slot->setBypassed(entry.slot->isBypassed());
    for (std::size_t i = 0; i < slot->description().parameters.size(); ++i) {
        const auto index = static_cast<int>(i);
        slot->setParameter(index, entry.slot->parameter(index));
    }
    for (int i = 0; i <= slot->switchIndex(); ++i) {
        slot->setAutomationSlot(i, entry.slot->automationSlot(i));
    }
    if (currentSpec) {
        slot->prepare(*currentSpec);
    }
    entry.slot = std::move(slot);
    entry.isFileMissing = false;
    publish();
}

void RigController::publish() {
    engine::UnitChain chain;
    for (const auto& entry : entries) {
        chain.push_back(entry.slot);
    }
    player.setChain(std::move(chain));
    ++revision;
}

} // namespace valtor::model
