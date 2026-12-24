#pragma once

#include "engine/core/RigPlayer.h"
#include "model/rig/RigState.h"

#include <atomic>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string_view>
#include <vector>

namespace valtor::model {

/// What the interface needs to know about a unit in the rig.
struct UnitInfo {
    InstanceId instanceId;
    const engine::UnitDescription* description;
    bool isBypassed;
    std::vector<float> parameters;
    std::string file;
    bool isFileMissing;
    /// One for each knob and a last one for the on/off switch.
    std::vector<int> automationSlots;
    /// Why the file is missing.
    engine::FileProblem fileProblem = engine::FileProblem::none;
    engine::CapturedGear capturedGear = engine::CapturedGear::unknown;
};

/// Edits the rig. Safe to call from any thread except the audio thread.
class RigController {
public:
    explicit RigController(engine::RigPlayer& rigPlayer);

    /// Prepares every unit. Never call this while audio is running.
    void prepare(const engine::ProcessSpec& spec);

    /// Adds a unit before the given position. Returns nothing if the unit id is
    /// unknown.
    std::optional<InstanceId> addUnit(std::string_view unitId, int position);
    void removeUnit(InstanceId id);

    /// Moves a unit so that it ends up at the given position.
    void moveUnit(InstanceId id, int position);

    void setParameter(InstanceId id, int index, float value);
    void setBypassed(InstanceId id, bool shouldBeBypassed);

    /// Gives a knob, or the switch after the last knob, the first free
    /// automation slot. Returns nothing if all are taken.
    std::optional<int> assignAutomation(InstanceId id, int index);
    void clearAutomation(InstanceId id, int index);

    /// Returns false and keeps the current sound if the file can't be used.
    [[nodiscard]] bool loadFile(InstanceId id, const std::filesystem::path& file);

    /// Why the last call to loadFile() failed.
    [[nodiscard]] engine::FileProblem loadProblem() const;

    /// Goes back to the unit's built-in sound.
    void clearFile(InstanceId id);

    [[nodiscard]] std::vector<UnitInfo> units() const;

    /// The highest level after a unit since the last call.
    [[nodiscard]] float takePeak(InstanceId id);

    [[nodiscard]] std::vector<UnitState> state() const;

    /// Replaces all units. Units this version doesn't know are left out.
    void restore(const std::vector<UnitState>& states);

    [[nodiscard]] RigSnapshot snapshot() const;

    /// Goes back to a snapshot of this rig. Units that still exist keep their
    /// sound, so echoes and reverb don't stop.
    void restoreSnapshot(const RigSnapshot& snapshot);

    /// Changes whenever units are added, removed, moved, replaced or restored.
    [[nodiscard]] int structureRevision() const noexcept { return revision.load(); }

private:
    struct Entry {
        InstanceId instanceId;
        std::shared_ptr<engine::UnitSlot> slot;
        std::string file;
        bool isFileMissing = false;
    };

    /// Makes a slot that still has to be prepared, or nothing for an unknown id.
    [[nodiscard]] static std::shared_ptr<engine::UnitSlot>
    makeSlot(std::string_view unitId, const std::filesystem::path& file, bool& wasFileLoaded);

    // All of these expect the mutex to be held.
    [[nodiscard]] Entry* find(InstanceId id);
    [[nodiscard]] Entry makeEntry(const UnitState& state);
    [[nodiscard]] static bool isSlotUsed(const std::vector<Entry>& units, int automationSlot);
    static void applySettings(engine::UnitSlot& slot, const UnitState& state);
    static void restoreAutomation(
        engine::UnitSlot& slot, const UnitState& state, const std::vector<Entry>& others
    );
    void replaceSlot(Entry& entry, std::shared_ptr<engine::UnitSlot> slot);
    void publish();

    engine::RigPlayer& player;
    mutable std::mutex mutex;
    std::vector<Entry> entries;
    std::optional<engine::ProcessSpec> currentSpec;
    InstanceId nextInstanceId = 1;
    engine::FileProblem lastLoadProblem = engine::FileProblem::none;
    std::atomic<int> revision{0};
};

} // namespace valtor::model
