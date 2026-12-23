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

FetchContent_MakeAvailable(nlohmann_json)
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
