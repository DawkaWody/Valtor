#pragma once

#include "model/rig/RigController.h"

namespace valtor::model {

/// How long an echo lasts, compared with the beat.
enum class EchoLength { quarter, dottedEighth, eighth };

/// Sets the time of every delay to the tempo, in the scene that plays. Echoes that
/// would be too long for a unit are halved until they fit, which keeps them in
/// time. Returns the number of delays. The caller records the change for undo.
int setDelaysToTempo(RigController& rig, double beatsPerMinute, EchoLength length);

} // namespace valtor::model
