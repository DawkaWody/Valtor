# Valtor: App structure

Status: 2026-12-23. The repository, build system and a basic app that passes sound through exist (steps 1 and 2 of section 10). Folders below appear when their first file is written. The overall approach (one repository, separate modules, engine independent of the framework) was chosen in the interview. The details are proposals.

Related: [FEATURES.md](FEATURES.md), [DECISIONS.md](DECISIONS.md), [TECH.md](TECH.md), [CODING_STANDARDS.md](CODING_STANDARDS.md)

## 1. Modules

| Module | Responsibility | May depend on | JUCE |
|---|---|---|---|
| `engine` | All sound processing and the running signal graph | External audio libraries | No |
| `model` | Rigs, presets, scenes, sessions, undo, file formats | `engine` unit descriptions | No |
| `ui` | Shared interface: chain, graph, unit editors, browser | `model`, `engine` meters | Yes |
| `plugin` | VST3 and LV2, and the processor and editor that the standalone app reuses | All of the above | Yes |
| `standalone` | Devices, recording, practice tools, capture wizard | All of the above | Yes |
| `trainer` | Capture training add-on | None; talks to the app through files and process output | No (Python) |

Dependencies only point one way. `engine` never knows about presets or windows, so it can be tested without either.

## 2. Folders

```text
Valtor/
├── CMakeLists.txt
├── CLAUDE.md               Working rules for Claude
├── LICENSE
├── plan/                   Concept documents
├── cmake/                  Shared build settings
├── scripts/                Checks to run before a change is done
├── engine/
│   ├── core/               Signal graph, parameters, oversampling
│   ├── dsp/                Shared filters, delays, circuit parts
│   ├── units/
│   │   ├── dynamics/
│   │   ├── drive/
│   │   ├── eq/
│   │   ├── modulation/
│   │   ├── delay/
│   │   ├── reverb/
│   │   ├── pitch/
│   │   ├── filter/
│   │   └── utility/        Level and other neutral tools
│   ├── amp/                Preamp, tone stack and power amp sections
│   ├── cab/                Cabinets, microphones, IR loading
│   ├── neural/             NAM playback
│   ├── modulators/         LFO, envelope follower and step sequencer, and the bank that runs them
│   └── analysis/           Tuner, meters, spectrum
├── model/
│   ├── rig/                Chain, splits, scenes
│   ├── library/            Presets, saved amps, tags, search, bundles
│   ├── session/            Takes, notes, tempo
│   ├── settings/           Choices that belong to the computer
│   ├── history/            Undo and redo
│   └── variations/         Suggested changes to a rig, and listening to them
├── ui/
│   ├── theme/              Colours and look
│   ├── components/         Knobs, switches, meters
│   ├── chain/              Strip and focus view
│   ├── graph/              Cable view
│   ├── modulators/         Editor for modulators and what they move
│   ├── units/              Unit editors
│   ├── variations/         Limits, buttons and the thread that makes variations
│   └── browser/
├── plugin/
├── standalone/
│   ├── audio/              ASIO, WASAPI, JACK, live output setup
│   ├── recorder/           Takes: recording, playing, exporting
│   ├── practice/           Looper, metronome, backing tracks
│   └── capture/            Capture wizard
├── trainer/                Python add-on
├── content/
│   ├── presets/
│   ├── cabinets/
│   └── LICENSES.md         Source and licence of every item
├── translations/
├── tests/
│   ├── unit/               Engine and model, without JUCE
│   ├── app/                Processor and editor
│   ├── sound/              Reference input and approved output
│   └── performance/
├── packaging/              AUR, archive, Windows installer
├── external/               Pinned third-party libraries
└── .github/workflows/      Automatic builds
```

## 3. Units

Every amp, pedal and effect is a unit with the same shape, so 60 units don't become 60 special cases. Each has:

- **Description:** permanent ID, name, category, tags, sound hint, circuit hint
- **Parameters:** permanent ID, range, default, unit of measure
- **Processor:** prepare, process, reset, reported delay
- **Test set:** silence, extreme settings, sound reference, performance limit

The browser, editor, presets and automation all read the description. A standard editor is generated from it, and only units that need more get a custom one.

IDs never change after release, so old presets keep loading.

## 4. Amps and cabinets

- An amp is made of preamp, tone stack, power amp and cabinet sections with standard connections
- Built-in amps are saved combinations of these sections; the amp builder edits the same data
- `AmpCircuit` joins the sections that `AmpParts` names. `TubeAmpUnit` turns a list of parameters into such parts, so an amp is little more than its description
- Parameters are on the front panel or are components. The unit editor shows the two groups on separate pages
- A new part needs a new circuit. Each amp has a second one ready, which is built from the new parts, runs unheard until it has settled, and then fades in. Curves of tubes are calculated beforehand and shared by all amps
- A capture replaces the sections it covers: an amp head keeps the cabinet, a full amp hides it

## 5. Signal flow

```text
Input > calibration > tuner tap > rig graph > master > output
              |                                  |
              +-- dry recording                  +-- wet recording, live output
```

- In the standalone app, recorder, metronome, looper and backing track are `AudioTool`s around the rig. `AudioToolChain` runs them in a fixed order.
- The recorder comes first, so it hears the guitar before anything changes it. Then come the player for takes, which replaces the guitar, the looper, the backing track, and the metronome last. So neither recordings nor loops contain clicks, and loops don't contain the backing track.
- The metronome also keeps the time. Each tool that records has its own `StartCue`, which waits for the count-in or the first note.
- A take gets its files after it has begun. Until then its sound waits in memory, so a cancelled count-in leaves nothing on the disk.
- Backing tracks at normal speed and pitch are played as they are. Otherwise a `StretchedReader` changes them. Its delay stays hidden, because it reads ahead in the track, past the end of a loop too. The guitar is never delayed.
- The metronome holds the tempo. Opening a session sets it, and the open session saves it.
- The rig is one graph. The chain and cable views are two ways to show it.
- For now the graph has a fixed shape: a series of units that can split into two paths and merge again, several times but not inside each other. `Routing` in `engine/core` describes it for playing, saving, undo and the interface alike.
- Each path ends with its mix, a unit with level and pan that is never listed in the browser.
- Graphs too complex for the chain view show the unusual part as a single block that opens in the cable view.
- Parallel paths are time-aligned automatically when units have different delays.

### Modulators

- A rig has up to 8 modulators, each moving up to 16 knobs. Switches and lists can't be moved.
- `ModulatorBank` in `engine/modulators` holds the settings and calculates a new value every 32 samples. That count ignores the blocks of the host, so the block size doesn't change the sound. While modulators exist, `RigChain` plays in sections of at most that length. Without them it plays whole blocks, as before.
- Each `UnitSlot` knows which modulators move its knobs and how far. It adds them to the position of the knob, where logarithmic knobs move by equal ratios, and hands the result to the unit, which smooths it like any other knob. The position that was set stays as it is.
- Because this belongs to the unit, it follows the unit when that moves, is removed, undone or saved. Files store it with each unit under `modulation`, so they need no reference to units. `modulators` holds the settings by number.
- The envelope follower hears the guitar where it enters the rig.
- The tempo comes in as a `SongTime` for each block. The plugin gets it from the DAW. In the app, `MetronomePlayHead` stands in for a DAW and passes on the metronome's tempo, and its beats while something follows them. An exported take starts with a beat.
- While a song plays, modulators in tempo depend only on the position in it, also the random shape. So every export is the same.

## 6. Threads

| Thread | Work |
|---|---|
| Audio | Runs the prepared graph, nothing else |
| Interface | Drawing and editing |
| Loader | Builds graphs, reads captures and IRs |
| Disk | Writes recordings, reads backing tracks |
| Variations | Plays a riff through a copy of the rig, only after a click on Suggest |
| Trainer | Separate process |

An edit follows this path: the interface changes the rig, the loader prepares a new graph, and the audio thread switches to it with a short crossfade. Simple knob moves go straight to the audio thread through a lock-free queue.

All scenes of a rig share its units, and every unit holds its knobs and switch for each scene. Switching only changes one number that the units read, so it needs no new graph and has no gap. Modulators and what they move are the same in all scenes. An amp used in one scene only still has to be loaded, but costs no processor time while it is off.

### Variations

- `makeVariations()` draws a few changes from a seed, plays a short artificial guitar riff through a copy of the rig, matches the level with the level knobs that the rig has, and drops what is silent, too loud, too quiet or hardly different. Parts of an amp may be exchanged, one at a time, but never its kind of preamp, because that would be another amp.
- It knows units only by their descriptions. `roleOf()` reads the words of a knob's id, for example `level`, `pan` or `feedback`. A new knob that shouldn't move freely needs an id with such a word, or a new word there.
- While the user listens to a variation, the rig really is changed, and `VariationAudition` remembers the difference. Everything that saves the rig asks it for the original. Only takes and exports with the current rig store what is heard.
- Any other edit, another scene, undo, closing the panel or closing the editor brings the original back first. Code that edits the rig outside `MainView` must call `VariationAudition::stop()` before it records an undo step.

## 7. Plugin automation

DAWs work best with a fixed parameter list, but a Valtor rig can change at any time. The plugin therefore exposes:

- 128 automation slots that can be assigned to any knob or switch. An assigned slot takes the name of its knob
- Fixed parameters for input and output level and for the scene, and later bypass

Knobs in automation slots are the same in all scenes, so selecting a scene never moves another parameter.

Assignments are saved with the rig.

Modulators move a knob around the value that the DAW sends. The DAW never sees the movement.

## 8. Where user data lives

| | Linux | Windows |
|---|---|---|
| Presets, saved amps, IRs, captures | `~/.local/share/valtor` | `%APPDATA%\Valtor` |
| Settings, including the quality | `~/.config/valtor` | `%APPDATA%\Valtor` |
| Sessions | User's choice, default `~/Music/Valtor` | User's choice, default `Music\Valtor` |

Presets are `presets/*.valtorpreset` and saved amps `amps/*.valtoramp`. A saved amp holds the format version, its name, the unit and the values of its parameters.

A session is a folder that can be copied or moved as a whole:

```text
Blues in A/
├── session.json        Name, tempo, notes, backing track and the list of takes
└── take-1/
    ├── dry.wav         The guitar as the device sent it, mono
    ├── wet.wav         The finished sound, stereo, moved forward by the delay of the rig
    ├── rig.json        The rig with its scenes at the start of the take
    └── unfinished.json Only while recording, and after a crash
```

- `backingTrack` in `session.json` holds the file, loop, speed, pitch and volume. A path that isn't absolute starts in the session's folder. Tracks are not copied, so one that is moved can't be found any more, but its entry is kept.
- Both sound files are made complete on the disk every second. A crash or power cut costs at most the last second or so, and the next start offers the take again.
- Changes to knobs or scenes during a take are heard in `wet.wav` but not stored in `rig.json`. If they change the delay of the rig, the rest of `wet.wav` is off by the difference.
- Recording stops by itself while 100 MB are still free, so that the session can be saved.

The standalone app and several plugin copies may use the library at once. Files are written in full before replacing the old version, and changes are picked up by the others.

A DAW project stores the full rig. IRs and captures are referenced by content, with an option to embed them so the project works on another computer.

## 9. Working rules

The full rules are in [CODING_STANDARDS.md](CODING_STANDARDS.md). The most important ones:

- Every unit ships with its tests and description
- No allocation, locks or file access in the audio thread
- `engine` and `model` never include JUCE
- Approved sound references change only after you have listened to the difference
- Every bundled sound file is listed in `content/LICENSES.md`
- Interface text goes through the translation system

## 10. First steps (milestone M1)

1. Repository, build system and automatic builds on both systems
2. Empty standalone app that passes sound through, used for the early checks in TECH.md
3. Engine core with the unit interface and test tools
4. First units: noise gate, mid-push overdrive, digital delay, room reverb, parametric EQ
5. First amp and cabinet, with IR loading
6. Chain strip, focus view and tuner

M1 is done when you can play through one full rig on your Linux and Windows machines within the latency target.
