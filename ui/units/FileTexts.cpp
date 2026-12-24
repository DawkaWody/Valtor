#include "ui/units/FileTexts.h"

namespace valtor::ui {

namespace {

juce::String gearText(engine::CapturedGear gear) {
    using enum engine::CapturedGear;
    switch (gear) {
    case unknown:
        return TRANS(
            "The file doesn't say what was captured. "
            "If it includes a speaker, switch the cabinet off."
        );
    case amp:
        return TRANS("Captured from an amp without its speaker. Put a cabinet after it.");
    case ampWithCabinet:
        return TRANS(
            "Captured from an amp with its speaker. "
            "Switch the cabinet off, or you will hear two."
        );
    case pedal:
        return TRANS("Captured from a pedal. Put it before an amp.");
    }
    jassertfalse;
    return {};
}

} // namespace

FileTexts fileTextsFor(engine::FileKind kind) {
    if (kind == engine::FileKind::neuralCapture) {
        return {
            .loadButton = TRANS("Load capture..."),
            .removeButton = TRANS("Remove capture"),
            .dialogTitle = TRANS("Choose a Neural Amp Modeler capture"),
            .filePattern = "*.nam",
            .withoutFile = TRANS("No capture loaded"),
            .fileMissing = TRANS("Can't be loaded:"),
        };
    }
    return {
        .loadButton = TRANS("Load IR file..."),
        .removeButton = TRANS("Use built-in"),
        .dialogTitle = TRANS("Choose an impulse response"),
        .filePattern = "*.wav",
        .withoutFile = TRANS("Built-in response"),
        .fileMissing = TRANS("File not found, using built-in:"),
    };
}

juce::String problemText(engine::FileProblem problem) {
    using enum engine::FileProblem;
    switch (problem) {
    case none:
    case unspecified:
        return {};
    case unreadable:
        return TRANS("The file doesn't exist or can't be opened.");
    case tooLarge:
        return TRANS("The file is much larger than a normal capture.");
    case damaged:
        return TRANS("The file is damaged or isn't a capture.");
    case madeByNewerVersion:
        return TRANS("The capture was made with a newer version of NAM than Valtor knows.");
    case unsupportedType:
        return TRANS("Valtor can't play this type of capture without risking dropouts.");
    case unsupportedSampleRate:
        return TRANS("The capture has an unusual sample rate.");
    case tooDemanding:
        return TRANS("The capture needs more processing power than one processor core has.");
    }
    jassertfalse;
    return {};
}

juce::String fileHint(const model::UnitInfo& unit) {
    if (unit.isFileMissing) {
        return problemText(unit.fileProblem);
    }
    if (unit.description->fileKind != engine::FileKind::neuralCapture) {
        return {};
    }
    if (unit.file.empty()) {
        return TRANS(
            "Load a capture file (.nam) to hear it. Until then, the sound passes through."
        );
    }
    return gearText(unit.capturedGear);
}

} // namespace valtor::ui
