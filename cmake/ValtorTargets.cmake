# Helpers that give every Valtor target the same settings.

if(MSVC)
    set(VALTOR_STRICT_OPTIONS /W4 /WX /permissive- /utf-8)
else()
    set(VALTOR_STRICT_OPTIONS -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion
                              -Wnon-virtual-dtor -Woverloaded-virtual -Werror)
endif()

# Adds a static library whose own sources are compiled with strict warnings.
# Headers are included from the repository root, e.g. "engine/core/Unit.h".
function(valtor_add_library target)
    add_library(${target} STATIC ${ARGN})
    target_compile_options(${target} PRIVATE ${VALTOR_STRICT_OPTIONS})
    target_include_directories(${target} PUBLIC "${PROJECT_SOURCE_DIR}")
endfunction()

# Adds Valtor sources to a target that also compiles JUCE modules, so that only
# our files get the strict warnings.
function(valtor_add_strict_sources target)
    target_sources(${target} PRIVATE ${ARGN})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}")
    set_source_files_properties(${ARGN} PROPERTIES COMPILE_OPTIONS "${VALTOR_STRICT_OPTIONS}")
endfunction()

# Lets a static library use JUCE headers without compiling the JUCE modules into
# it. The app, plugin and test targets compile the modules exactly once each.
function(valtor_use_juce_headers target)
    target_link_libraries(${target} PUBLIC valtor_juce_config)
    foreach(module IN LISTS ARGN)
        target_include_directories(${target} SYSTEM PUBLIC
            $<TARGET_PROPERTY:${module},INTERFACE_INCLUDE_DIRECTORIES>)
        target_compile_definitions(${target} PRIVATE
            $<TARGET_PROPERTY:${module},INTERFACE_COMPILE_DEFINITIONS>)
    endforeach()
endfunction()
