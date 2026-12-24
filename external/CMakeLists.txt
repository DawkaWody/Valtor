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

# These two are only downloaded, because their own build files would also build
# tools and tests. The folder named by SOURCE_SUBDIR doesn't exist, which tells
# CMake not to use those files.
FetchContent_Declare(eigen
    URL https://gitlab.com/libeigen/eigen/-/archive/5.0.1/eigen-5.0.1.tar.gz
    URL_HASH SHA256=e9c326dc8c05cd1e044c71f30f1b2e34a6161a3b6ecf445d56b53ff1669e3dec
    SOURCE_SUBDIR not-used)

FetchContent_Declare(neural_amp_modeler_core
    URL https://github.com/sdatkinson/NeuralAmpModelerCore/archive/refs/tags/v0.6.2.tar.gz
    URL_HASH SHA256=c5431689c06970f4314d7457558b0de6a399a7a2ec373cd9c41a3a28517ed4af
    SOURCE_SUBDIR not-used)

FetchContent_MakeAvailable(nlohmann_json eigen neural_amp_modeler_core)
include(NeuralAmpModelerCore.cmake)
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
