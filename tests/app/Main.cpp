#include <catch2/catch_session.hpp>
#include <juce_gui_basics/juce_gui_basics.h>

#include <atomic>
#include <iostream>

namespace {

/// JUCE only prints failed assertions. This makes them fail the test run.
class AssertionLogger final : public juce::Logger {
public:
    AssertionLogger() { setCurrentLogger(this); }

    ~AssertionLogger() override { setCurrentLogger(nullptr); }

    [[nodiscard]] bool hasSeenFailure() const { return hasFailed; }

private:
    void logMessage(const juce::String& message) override {
        std::cerr << message << '\n';
        if (message.contains("Assertion failure")) {
            hasFailed = true;
        }
    }

    std::atomic<bool> hasFailed{false};
};

} // namespace

int main(int argc, char* argv[]) {
    const AssertionLogger logger;
    const juce::ScopedJuceInitialiser_GUI juceRuntime;
    const int result = Catch::Session().run(argc, argv);
    return result == 0 && logger.hasSeenFailure() ? 1 : result;
}
