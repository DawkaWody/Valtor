#include "engine/amp/ToneControls.h"

#include "engine/dsp/Taper.h"

namespace valtor::engine {

namespace {

/// Values of a 1960s American combo with separate treble, mid and bass knobs.
constexpr ToneStackParts americanParts{
    .trebleOhms = 250e3,
    .bassOhms = 250e3,
    .midOhms = 10e3,
    .slopeOhms = 100e3,
    .trebleFarads = 250e-12,
    .bassFarads = 100e-9,
    .midFarads = 47e-9,
};

/// Values in the British style, which leave more mids than the American ones.
constexpr ToneStackParts britishParts{
    .trebleOhms = 250e3,
    .bassOhms = 1e6,
    .midOhms = 25e3,
    .slopeOhms = 47e3,
    .trebleFarads = 470e-12,
    .bassFarads = 22e-9,
    .midFarads = 22e-9,
};

constexpr double trebleTaper = 0.3;
constexpr double americanBassTaper = 0.3;
constexpr double britishBassTaper = 0.1;
/// Makes the middle of both shelving knobs flat.
constexpr double shelvingTaper = 0.1;

} // namespace

ToneControls::ToneControls(ToneStackKind stackKind) noexcept
    : kind(stackKind)
    , stack(stackKind == ToneStackKind::american ? americanParts : britishParts) {}

void ToneControls::prepare(double sampleRate) noexcept {
    stack.prepare(sampleRate);
    shelving.prepare(sampleRate);
}

void ToneControls::reset() noexcept {
    stack.reset();
    shelving.reset();
}

void ToneControls::setKnobs(double treble, double mid, double bass) noexcept {
    if (kind == ToneStackKind::shelving) {
        shelving.setControls(
            audioTaper(treble, shelvingTaper), mid, audioTaper(bass, shelvingTaper)
        );
        return;
    }
    const double bassTaper = kind == ToneStackKind::american ? americanBassTaper : britishBassTaper;
    stack.setControls(audioTaper(treble, trebleTaper), mid, audioTaper(bass, bassTaper));
}

double makeUpGain(ToneStackKind kind) noexcept {
    switch (kind) {
    case ToneStackKind::british:
        return 0.6;
    case ToneStackKind::shelving:
        return 3.5;
    case ToneStackKind::american:
        break;
    }
    return 1.0;
}

} // namespace valtor::engine
