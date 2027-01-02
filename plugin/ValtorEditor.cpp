#include "plugin/ValtorEditor.h"

#include "plugin/UserDataFolder.h"

namespace valtor::plugin {

namespace {

constexpr int defaultWidth = 920;
constexpr int defaultHeight = 660;
constexpr int minimumWidth = 640;
constexpr int minimumHeight = 580;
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
              .audition = valtorProcessor.variationAudition(),
              .automation = valtorProcessor.automationHost(),
              .quality = valtorProcessor.qualitySetting(),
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
    view.onSceneSelected = [&valtorProcessor] { valtorProcessor.notifySceneSelected(); };
    addAndMakeVisible(view);
    setResizable(true, true);
    setResizeLimits(minimumWidth, minimumHeight, maximumWidth, maximumHeight);
    setSize(defaultWidth, defaultHeight);
}

ValtorEditor::~ValtorEditor() {
    setLookAndFeel(nullptr);
}

bool ValtorEditor::keyPressed(const juce::KeyPress& key) {
    return view.keyPressed(key);
}

void ValtorEditor::resized() {
    view.setBounds(getLocalBounds());
}

} // namespace valtor::plugin
