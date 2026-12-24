# Builds the parts of NeuralAmpModelerCore that Valtor uses.
#
# Its loader finds model types through objects that register themselves, which
# the linker drops from a static library. Valtor calls the functions of the
# model types it supports directly instead, so nothing needed can be dropped,
# and the types it refuses are left out.
set(nam_folder "${neural_amp_modeler_core_SOURCE_DIR}/NAM")
add_library(neural_amp_modeler_core STATIC
    "${nam_folder}/activations.cpp"
    "${nam_folder}/conv1d.cpp"
    "${nam_folder}/dsp.cpp"
    "${nam_folder}/get_dsp.cpp"
    "${nam_folder}/lstm.cpp"
    "${nam_folder}/nam_file.cpp"
    "${nam_folder}/ring_buffer.cpp"
    "${nam_folder}/wav.cpp"
    "${nam_folder}/wavenet/a2_fast.cpp"
    "${nam_folder}/wavenet/model.cpp"
    "${nam_folder}/wavenet/slimmable.cpp")

# The library includes "json.hpp" without a folder.
target_include_directories(neural_amp_modeler_core SYSTEM PUBLIC
    "${neural_amp_modeler_core_SOURCE_DIR}"
    "${eigen_SOURCE_DIR}"
    "${nlohmann_json_SOURCE_DIR}/include/nlohmann")
target_link_libraries(neural_amp_modeler_core PUBLIC nlohmann_json::nlohmann_json)
target_compile_definitions(neural_amp_modeler_core
    PUBLIC NAM_ENABLE_A2_FAST NAM_SAMPLE_FLOAT
    PRIVATE $<$<BOOL:${WIN32}>:NOMINMAX;WIN32_LEAN_AND_MEAN>)

# No option for newer processors, such as AVX2: the plugin would crash on older
# ones, and every 64-bit x86 processor has the SSE2 used by default.
# Optimised in debug builds too, which couldn't play in real time otherwise.
# Visual Studio cannot combine that with the runtime checks of its debug builds.
if(MSVC)
    target_compile_options(neural_amp_modeler_core PRIVATE /w /utf-8)
else()
    target_compile_options(neural_amp_modeler_core PRIVATE -w -O3)
endif()
