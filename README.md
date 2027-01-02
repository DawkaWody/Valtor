# Valtor

A free virtual rig for electric guitar and bass, for Linux and Windows. It runs on its own or as a VST3 or LV2 plugin in a DAW.

**Status: early development.** Valtor has one complete rig so far: a clean amp, an open-back cabinet that can also load your own impulse responses (WAV), a player for Neural Amp Modeler captures (.nam), an overdrive, noise gate, EQ, delay, reverb and a tuner. You can undo changes, save presets, and let a DAW automate any knob. The app records takes that you can play through another sound later. The interface is a prototype, and sounds may still change between versions. See [the feature plan](plan/FEATURES.md).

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

The strip shows your rig from guitar to speakers. Click a unit to see its knobs, drag it to move it, and press **+** to add another. **Browse** opens all units and presets, with search and favourites.

In a DAW, press **Automate...** on a unit to choose which of its knobs the DAW can move. They then appear in the DAW under their own names.

**Record** opens the recorder. Press **Record** or R. **Start** chooses whether the take begins at once, after a count-in, or with your first note; pressing again while it waits cancels it. A take keeps your dry guitar, the finished sound and the rig as it was at the start; later changes to knobs and scenes are heard, but not stored as settings. To change the sound afterwards, select the take, press **Load its rig** if you want to start from it, then **Play through rig**, with **Loop** if you like, and turn the knobs. **Export...** writes the take as it was recorded or with the current rig. Each session remembers the tempo of the metronome. Sessions are kept in `Music/Valtor`, or in the folder chosen under **Details**.

**Backing track** plays a WAV, FLAC, OGG or MP3 file to practise with. **Loop from** and **Loop to** repeat a section. **Speed** and **Pitch** change one without the other, and **Normal** brings both back. The track, its loop and these settings are saved with the open session.

On Windows, use an ASIO driver made for your interface if there is one. Otherwise choose **Windows Audio (Exclusive Mode)** and the smallest buffer that doesn't crackle. Plug your headphones into the same interface as the guitar.

On Linux with PipeWire, ask for a small buffer to get a low delay:

```sh
PIPEWIRE_LATENCY=64/48000 ./Valtor
```

## Contributing

Read the [coding standards](plan/CODING_STANDARDS.md) and run `scripts/check.sh`.

## Licence

Valtor's code is under the [GNU GPL, version 3](LICENSE). It uses JUCE under the AGPLv3 and [other libraries](external/THIRD_PARTY.md).
