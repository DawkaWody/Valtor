# Valtor

Virtual guitar and bass rig: a standalone app plus VST3 and LV2 plugins, for Linux and Windows. C++20, JUCE 9, CMake, GPLv3.

## Read first
- `plan/CODING_STANDARDS.md`: follow it for every change
- `plan/APP_STRUCTURE.md`: where things belong
- `plan/DECISIONS.md`: what was decided and why. Ask before going against it
- `plan/FEATURES.md`, `plan/TECH.md`: scope and technology

## Commands
- Configure: `cmake --preset debug`
- Build: `cmake --build --preset debug`
- Test: `ctest --preset debug`
- Everything required before a change is done: `scripts/check.sh`
- Picture of the editor: `VALTOR_SNAPSHOT_DIR=<folder> ctest --preset debug -R Editor`

The first build compiles JUCE and takes several minutes. Later builds take seconds.

## Rules that are easy to break
- No allocation, locks, files or logging on the audio thread
- `engine/` and `model/` never use JUCE
- Unit, parameter and plugin IDs never change after release
- Only the user approves changed sound references, after listening
- Valtor never uses the network
- Say openly what was not tested, such as Windows or real hardware
