#include "plugin/ValtorEditor.h"

#include "plugin/UserDataFolder.h"

namespace valtor::plugin {

namespace {

constexpr int defaultWidth = 920;
constexpr int defaultHeight = 620;
constexpr int minimumWidth = 640;
constexpr int minimumHeight = 540;
constexpr int maximumWidth = 3840;
constexpr int maximumHeight = 2160;

} // namespace

ValtorEditor::ValtorEditor(ValtorProcessor& valtorProcessor)
    : AudioProcessorEditor(valtorProcessor)
    , view(
          valtorProcessor.parameterState(),
          {
              .rig = valtorProcessor.rigController(),
              .history = valtorProcessor.rigHistory(),
              .automation = valtorProcessor.automationHost(),
              .libraryFolder = userDataFolder(),
          },
          {
              .inputPeak = valtorProcessor.inputMeter(),
              .outputPeak = valtorProcessor.outputMeter(),
              .tuner = {.samples = valtorProcessor.inputTap(), .sampleRate = [&valtorProcessor] {
                            return valtorProcessor.getSampleRate();
                        }},
          }
      ) {
    setLookAndFeel(&lookAndFeel);
    view.onRigEdited = [&valtorProcessor] { valtorProcessor.notifyRigEdited(); };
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
