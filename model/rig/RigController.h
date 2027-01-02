#pragma once

#include "engine/core/RigPlayer.h"
#include "model/rig/ControlChange.h"
#include "model/rig/ModulatorSettings.h"
#include "model/rig/RigState.h"

#include <array>
#include <atomic>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace valtor::model {

/// How modulators move one knob.
struct KnobModulation {
    /// The share of its travel, from -1 to 1, for each modulator that moves it.
    std::array<std::optional<float>, engine::numModulators> amounts{};
    /// Where the knob is at this moment, from 0 to 1.
    float position = 0.0F;

    [[nodiscard]] bool isModulated() const;
};

/// What the interface needs to know about a modulator.
struct ModulatorInfo {
    int number = 0; // From 0.
    engine::ModulatorKind kind = engine::ModulatorKind::lfo;
    std::vector<float> parameters;
    /// Where it is at this moment, from -1 to 1.
    float value = 0.0F;
};

/// What the interface needs to know about a unit in the rig.
struct UnitInfo {
    InstanceId instanceId = 0;
    const engine::UnitDescription* description = nullptr;
    /// True for the level and pan at the end of a path. It can't be moved or
    /// switched off, and is removed together with its path.
    bool isPathMix = false;
    bool isBypassed = false;
    std::vector<float> parameters;
    std::string file;
    bool isFileMissing = false;
    /// One for each knob and a last one for the on/off switch.
    std::vector<int> automationSlots;
    /// Why the file is missing.
    engine::FileProblem fileProblem = engine::FileProblem::none;
    engine::CapturedGear capturedGear = engine::CapturedGear::unknown;
    /// One for each knob, moved or not.
    std::vector<KnobModulation> modulation{};
};

/// Edits the rig. Safe to call from any thread except the audio thread.
class RigController {
public:
    explicit RigController(engine::RigPlayer& rigPlayer);

    /// Prepares every unit. Never call this while audio is running.
    void prepare(const engine::ProcessSpec& spec);

    /// Silences every unit and begins with the present settings, much faster than
    /// preparing again. Never call this while audio is running.
    void restart();

    /// Adds a unit before the given place. Returns nothing if the unit id or the
    /// place is unknown.
    std::optional<InstanceId> addUnit(std::string_view unitId, const engine::Place& place);

    /// Like the other addUnit, but the unit starts with saved settings. Scenes that are
    /// missing there get those of the first.
    std::optional<InstanceId> addUnit(const UnitState& state, const engine::Place& place);

    /// Removes a unit. Removing the mix of a path removes the path with its
    /// units, and the other path becomes part of the series.
    void removeUnit(InstanceId id);

    /// Moves a unit so that it ends up at the given place.
    void moveUnit(InstanceId id, const engine::Place& place);

    /// Splits the chain around a unit, which goes to the first path, or at the
    /// end. Returns the mix of the empty second path, or nothing if the unit is
    /// already on a path.
    std::optional<InstanceId> addSplit(std::optional<InstanceId> unit);

    /// Knobs and switches change in the scene that plays, or in all scenes if the
    /// DAW moves them. Units, their order and their files belong to all scenes.
    void setParameter(InstanceId id, int index, float value);
    void setBypassed(InstanceId id, bool shouldBeBypassed);

    /// Makes several changes in one scene. Leaves out controls that aren't where a
    /// change expects them any more, and those that belong to the DAW.
    void applyChanges(int scene, std::span<const ControlChange> changes);

    /// Gives a knob, or the switch after the last knob, the first free
    /// automation slot. Returns nothing if all are taken.
    std::optional<int> assignAutomation(InstanceId id, int index);
    void clearAutomation(InstanceId id, int index);

    /// Adds a modulator that moves nothing yet, and returns its number. Returns
    /// nothing if the rig has as many as it can. Modulators belong to all scenes.
    std::optional<int> addModulator(engine::ModulatorKind kind);

    /// The knobs that it moved go back to where they were set.
    void removeModulator(int modulator);
    void setModulatorParameter(int modulator, int index, float value);
    [[nodiscard]] std::vector<ModulatorInfo> modulators() const;

    /// Lets a modulator move a knob by up to this share of its travel, from -1 to 1.
    /// Returns false if that isn't a knob, or the modulator moves too many already.
    bool setModulation(InstanceId id, int index, int modulator, float amount);
    void clearModulation(InstanceId id, int index, int modulator);

    /// The names of the scenes and which one plays.
    [[nodiscard]] SceneList scenes() const;

    /// Plays a scene. An empty one starts as a copy of the scene that plays now.
    /// Returns true if that has changed the rig.
    bool selectScene(int scene);

    /// Gives another scene all settings of the scene that plays now.
    void copySceneTo(int destination);

    /// Empty scenes can't have a name.
    void renameScene(int scene, std::string_view name);

    /// Returns false and keeps the current sound if the file can't be used.
    [[nodiscard]] bool loadFile(InstanceId id, const std::filesystem::path& file);

    /// Why the last call to loadFile() failed.
    [[nodiscard]] engine::FileProblem loadProblem() const;

    /// Goes back to the unit's built-in sound.
    void clearFile(InstanceId id);

    /// Every unit in playing order, with the mix of each path after its units.
    [[nodiscard]] std::vector<UnitInfo> units() const;

    /// The units and how they are connected.
    [[nodiscard]] engine::Routing<UnitInfo> layout() const;

    /// The highest level after a unit since the last call.
    [[nodiscard]] float takePeak(InstanceId id);

    [[nodiscard]] RigUnits state() const;

    /// Replaces all units. Units this version doesn't know are left out.
    void restore(const RigUnits& states);

    [[nodiscard]] RigSnapshot snapshot() const;

    /// What is saved of a snapshot.
    [[nodiscard]] static RigUnits unitsOf(const RigSnapshot& snapshot);

    /// Goes back to a snapshot of this rig. Units that still exist keep their
    /// sound, so echoes and reverb don't stop.
    void restoreSnapshot(const RigSnapshot& snapshot);

    /// Changes whenever units are added, removed, moved, replaced or restored.
    [[nodiscard]] int structureRevision() const noexcept { return revision.load(); }

private:
    struct Entry {
        InstanceId instanceId = 0;
        std::shared_ptr<engine::UnitSlot> slot;
        std::string file;
        bool isFileMissing = false;
        bool isPathMix = false;
    };

    [[nodiscard]] static UnitInfo
    infoFor(const Entry& entry, const engine::ModulatorValues& modulatorValues);
    [[nodiscard]] static std::vector<KnobModulation>
    modulationOf(const engine::UnitSlot& slot, const engine::ModulatorValues& values);
    /// Whether a unit has this knob or switch.
    [[nodiscard]] static bool isControl(const Entry* entry, int index);

    // All of these expect the mutex to be held.
    [[nodiscard]] Entry* find(InstanceId id);
    [[nodiscard]] std::optional<engine::Place> placeOf(InstanceId id) const;
    [[nodiscard]] std::optional<Entry> makeEntry(const UnitState& state);
    [[nodiscard]] Entry makePathMix(const UnitState& state, int path);
    [[nodiscard]] SceneList currentScenes() const;
    void copyPlayingSceneTo(int destination);
    void applyScenes(const SceneList& scenes);
    void start(Entry& entry, const UnitState& state);
    [[nodiscard]] bool removePath(InstanceId mixId);
    void replaceSlot(Entry& entry, std::shared_ptr<engine::UnitSlot> slot);
    [[nodiscard]] engine::SlotRouting slots() const;
    void publish();

    engine::RigPlayer& player;
    mutable std::mutex mutex;
    engine::Routing<Entry> entries;
    /// Restoring another rig makes a new one, so the old rig fades out unchanged.
    std::shared_ptr<engine::SceneSelection> selection = std::make_shared<engine::SceneSelection>();
    /// Made anew for another rig for the same reason.
    std::shared_ptr<engine::ModulatorBank> modulatorBank =
        std::make_shared<engine::ModulatorBank>();
    /// Which scenes are in use is known by the selection alone.
    std::array<std::string, engine::numScenes> sceneNames;
    std::optional<engine::ProcessSpec> currentSpec;
    InstanceId nextInstanceId = 1;
    engine::FileProblem lastLoadProblem = engine::FileProblem::none;
    std::atomic<int> revision{0};
};

} // namespace valtor::model
