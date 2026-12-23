# Valtor

A free virtual rig for electric guitar and bass, for Linux and Windows. It runs on its own or as a VST3 or LV2 plugin in a DAW.

**Status: early development.** Valtor currently passes your instrument through with input and output level controls. There are no amps or effects yet. See [the feature plan](plan/FEATURES.md).

## Build on Linux

You need CMake 3.25 or newer, Ninja, GCC or Clang with C++20 support, and the development packages for ALSA, JACK, FreeType, Fontconfig and X11. The exact Ubuntu packages are listed in [the build workflow](.github/workflows/build.yml).

```sh
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

## Build on Windows

You need Visual Studio 2022 with C++ and CMake 3.25 or newer.

```sh
cmake --preset windows
cmake --build --preset windows-debug
ctest --preset windows-debug
```

The app is in `build/<preset>/standalone/ValtorApp_artefacts` and the plugins are in `build/<preset>/plugin/ValtorPlugin_artefacts`. Use the `release` or `windows-release` preset for playing.

## First sound

Sound is off at first to prevent feedback. Use headphones, choose your input under **Audio settings**, then tick **Sound on**.

On Linux with PipeWire, ask for a small buffer to get a low delay:

```sh
PIPEWIRE_LATENCY=64/48000 ./Valtor
```

## Contributing

Read the [coding standards](plan/CODING_STANDARDS.md) and run `scripts/check.sh`.

## Licence

Valtor's code is under the [GNU GPL, version 3](LICENSE). It uses JUCE under the AGPLv3 and [other libraries](external/THIRD_PARTY.md).
