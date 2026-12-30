# Third-party libraries, pinned by version and checksum.
# Every change here also needs an entry in THIRD_PARTY.md.

include(FetchContent)

FetchContent_Declare(juce
    URL https://github.com/juce-framework/JUCE/archive/refs/tags/9.0.7.tar.gz
    URL_HASH SHA256=3c05d36036cd218d4102183e202175a73560b97b083ae3b31a39e02ea012d4d9
    SYSTEM)

FetchContent_Declare(nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
    URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
    SYSTEM)

# These are only downloaded. The own build files of the first two would also build
# tools and tests, and that of Signalsmith Stretch would download the other library
# without a checksum. The folder named by SOURCE_SUBDIR doesn't exist, which tells
# CMake not to use those files.
FetchContent_Declare(eigen
    URL https://gitlab.com/libeigen/eigen/-/archive/5.0.1/eigen-5.0.1.tar.gz
    URL_HASH SHA256=e9c326dc8c05cd1e044c71f30f1b2e34a6161a3b6ecf445d56b53ff1669e3dec
    SOURCE_SUBDIR not-used)

FetchContent_Declare(neural_amp_modeler_core
    URL https://github.com/sdatkinson/NeuralAmpModelerCore/archive/refs/tags/v0.6.2.tar.gz
    URL_HASH SHA256=c5431689c06970f4314d7457558b0de6a399a7a2ec373cd9c41a3a28517ed4af
    SOURCE_SUBDIR not-used)

FetchContent_Declare(signalsmith_stretch
    URL https://github.com/Signalsmith-Audio/signalsmith-stretch/archive/refs/tags/1.4.0.tar.gz
    URL_HASH SHA256=077235709ecf2a358545e3ca7bdf32859f70f5c9afb4493e078bd753c9aff284
    SOURCE_SUBDIR not-used)

FetchContent_Declare(signalsmith_linear
    URL https://github.com/Signalsmith-Audio/linear/archive/refs/tags/0.6.4.tar.gz
    URL_HASH SHA256=2cb10d84b96c626255ab46c4aa4c80f64ae532be487063cff6a08903c1445a56
    SOURCE_SUBDIR not-used)

FetchContent_MakeAvailable(
    nlohmann_json eigen neural_amp_modeler_core signalsmith_stretch signalsmith_linear)
include(NeuralAmpModelerCore.cmake)

# Both consist of headers only. Their warnings are not ours to fix.
add_library(valtor_signalsmith INTERFACE)
target_include_directories(valtor_signalsmith SYSTEM INTERFACE
    "${signalsmith_stretch_SOURCE_DIR}/include"
    "${signalsmith_linear_SOURCE_DIR}/include")

if(VALTOR_BUILD_APP)
    FetchContent_MakeAvailable(juce)
endif()

if(VALTOR_BUILD_TESTS)
    FetchContent_Declare(Catch2
        URL https://github.com/catchorg/Catch2/archive/refs/tags/v3.16.1.tar.gz
        URL_HASH SHA256=d16bd1b8b2364918bd472cb216394acb93bde6784890df0d91bccfb3f28d777d
        SYSTEM)
    FetchContent_MakeAvailable(Catch2)
    set(CMAKE_MODULE_PATH "${CMAKE_MODULE_PATH};${catch2_SOURCE_DIR}/extras" PARENT_SCOPE)
endif()

# Settings that every JUCE user in the project must share.
add_library(valtor_juce_config INTERFACE)
target_compile_definitions(valtor_juce_config INTERFACE
    JUCE_WEB_BROWSER=0      # Valtor is fully offline
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_JACK=$<BOOL:${UNIX}>
    JUCE_ASIO=$<BOOL:${WIN32}>)
