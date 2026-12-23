#include "plugin/ValtorEditor.h"

namespace valtor::plugin {

namespace {

constexpr int defaultWidth = 640;
constexpr int defaultHeight = 360;
constexpr int minimumWidth = 420;
constexpr int minimumHeight = 260;
constexpr int maximumWidth = 3840;
constexpr int maximumHeight = 2160;

} // namespace

ValtorEditor::ValtorEditor(ValtorProcessor& valtorProcessor)
    : AudioProcessorEditor(valtorProcessor)
    , view(
          valtorProcessor.parameterState(),
          valtorProcessor.inputMeter(),
          valtorProcessor.outputMeter()
      ) {
    setLookAndFeel(&lookAndFeel);
    addAndMakeVisible(view);
    setResizable(true, true);
    setResizeLimits(minimumWidth, minimumHeight, maximumWidth, maximumHeight);
    setSize(defaultWidth, defaultHeight);
}

ValtorEditor::~ValtorEditor() {
    setLookAndFeel(nullptr);
}

void ValtorEditor::resized() {
    view.setBounds(getLocalBounds());
}

} // namespace valtor::plugin
