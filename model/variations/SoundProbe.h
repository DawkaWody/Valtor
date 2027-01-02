#pragma once

#include "engine/core/RigPlayer.h"
#include "model/rig/RigController.h"
#include "model/variations/SoundPrint.h"
#include "model/variations/TestRiff.h"

#include <vector>

namespace valtor::model {

/// Plays the test riff through a copy of a rig, as fast as the computer can. The
/// original isn't touched. It may take a while, and files are loaded again.
class SoundProbe {
public:
    SoundProbe(const RigSnapshot& snapshot, float inputLevelDb);

    /// The copy. Its units have the same ids as those of the original.
    [[nodiscard]] const RigController& copy() const { return rig; }

    /// The sound with some changes to the scene that plays.
    [[nodiscard]] SoundPrint listenWith(const std::vector<ControlChange>& changes);

private:
    [[nodiscard]] SoundPrint listen();

    TestRiff riff = makeTestRiff();
    engine::RigPlayer player;
    RigController rig{player};
    int scene;
};

} // namespace valtor::model
