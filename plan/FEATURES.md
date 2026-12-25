# Valtor: Features

Status: concept phase, 2026-12-23. Frameworks and project structure are deliberately not covered here.

Items marked **(proposed)** were not chosen explicitly in the interview. They fill gaps and are open to change. Reasons for the main choices are in [DECISIONS.md](DECISIONS.md).

## 1. Summary

Valtor is a free, open-source virtual rig for electric guitar and bass on Linux and Windows. It runs as a standalone app for playing, practising and recording, and as a plugin inside a DAW. It aims for flexibility close to real gear: amps built from sections, effects in any order, movable microphones and neural captures of real equipment.

It has no time limits, forced restarts, paid tier, account or network use.

## 2. Ways to use it

### Plugin
- VST3 on Linux and Windows, LV2 on Linux only
- Same sound engine and preset library as the standalone app
- The full rig is stored inside the DAW project, so it reopens identically
- Knobs, switches and scenes can be automated from the DAW
- Reports its latency so the DAW can compensate **(proposed)**

### Standalone
- ASIO on Windows, recommended for low delay, with WASAPI as a fallback for computers without an ASIO driver
- Audio device selection with input level calibration **(proposed)**
- Recording, practice tools and neural capture (sections 8, 9 and 6)

### Live output to other programs
- Linux: direct ports through PipeWire/JACK
- Windows: output to a virtual audio cable that the user installs, with in-app setup instructions

## 3. Signal chain

- Default view: a left-to-right chain, reordered by dragging
- Splits into parallel paths that merge again, for dual amps or wet/dry rigs
- Advanced graph view with virtual cables for unusual routing
- Both views edit the same rig
- Mono input; the chain becomes stereo wherever a unit or split needs it
- Each unit has bypass; mix and output level where useful **(proposed)**

## 4. Amps

- Front-panel controls: gain, EQ, presence, master and channel switches
- Swappable components: preamp and power tubes, tone stack, bias, sag, transformer behaviour
- **Amp builder:** combine preamp, tone stack, power amp and cabinet sections into a new amp, then save it
- Target for 1.0: about 10 amps

Proposed split, 7 guitar and 3 bass:

| Guitar | Bass |
|---|---|
| Sparkling clean | Warm tube bass |
| Warm vintage clean | Modern clean bass |
| Chimey edge-of-breakup | Driven rock bass |
| Classic crunch | |
| Hot-rodded lead | |
| Modern high gain | |
| Tight metal | |

## 5. Cabinets and microphones

- Choice of cabinet, speaker and microphone type
- One or more microphones, dragged around the speaker
- Loading of the user's own impulse response (IR) files
- Per-microphone level, pan, polarity and delay alignment
- Target for 1.0: about 20 cabinets, proposed as 15 guitar and 5 bass

## 6. Neural captures

- Load existing NAM captures
- Create captures in the app: play a test signal through real gear, record the result, train a model
- Training runs locally; a supported GPU speeds it up but is not required
- Capture types: amp head, full amp with cabinet, drive pedal
- The type decides where a capture is offered in the chain, and warns about doubled cabinets **(proposed)**
- A capture is a snapshot of one setting. Moving between several captured knob positions is not planned

## 7. Effects

Target for 1.0: at least 50. The list below is a **proposed** catalogue of 60, organized as the browser would show it.

| Category | Units |
|---|---|
| Dynamics (6) | Studio compressor, pedal compressor, noise gate, limiter, transient shaper, volume swell |
| Drive (14) | Clean boost, treble boost, mid-push overdrive, transparent overdrive, amp-like overdrive, hard-clip distortion, tight high-gain distortion, scooped distortion, buzzsaw distortion, round fuzz, sustaining fuzz, octave fuzz, gated fuzz, bass drive with clean blend |
| EQ (4) | Graphic, parametric, tilt, high/low cut |
| Modulation (11) | Analog chorus, multi-voice chorus, flanger, through-zero flanger, 4-stage phaser, multi-stage phaser, optical tremolo, harmonic tremolo, vibrato, rotary speaker, ring modulator |
| Delay (7) | Tape, analog, digital, ping-pong, multi-tap, reverse, ducking |
| Reverb (7) | Room, spring, plate, hall, shimmer, ambient, gated |
| Pitch (6) | Analog octaver, polyphonic octaver, pitch shifter, harmonizer, pitch bend, detune |
| Filter (5) | Wah, auto-wah, envelope filter, formant filter, guitar synth |

Tempo-based effects sync to the tap tempo or the DAW tempo **(proposed for DAW tempo)**.

## 8. Recording (standalone)

- Each take stores the dry signal, the processed sound and the rig settings
- The amp and effects can be changed after recording, then exported again
- Sessions hold a backing track, tempo, notes and several takes
- Takes can be rated, renamed and exported
- WAV and FLAC export **(proposed)**

Not included: multitrack mixing, timeline editing or MIDI sequencing.

## 9. Practice tools

- Tuner, always available, with alternate and bass tunings
- Metronome with tap tempo that also drives delay times
- Looper with overdubs
- Backing track player with section looping and independent speed and pitch
- Count-in and start-on-first-note for looper and recorder, because 1.0 has no footswitch support **(proposed)**

## 10. Finding units and sounds

- Main tree by type, e.g. Drive > Fuzz
- Search, favourites and filter tags such as warm, vintage, metal or ambient
- Plain descriptive names, e.g. "Mid-push Overdrive"
- A short hint for each unit: how it sounds, and what kind of classic circuit it is based on
- 20 to 40 curated presets, labelled by genre and sound
- User presets in folders
- Presets exported and imported as files. Custom IRs and captures can be bundled in **(proposed)**

## 11. Shaping and performing

- **Scenes:** 8 snapshots of all knobs and switches inside a preset, switched with the keys 1 to 8 or from the DAW, with no gap in the sound
- **Modulators:** LFOs, envelope followers and step sequencers that can move any knob
- **Reamp audition:** loop a dry riff through the rig while turning knobs
- **Meters:** levels between units, plus a frequency analyzer
- **Variations:** randomize or suggest changes to the current rig, within user-set limits
- Undo and redo for rig changes

## 12. Interface

- Modern, clean layout; each unit has its own colour and recognizable knobs and switches
- Freely resizable
- The chain stays visible as a strip while the selected unit opens large for editing
- English at release, built to be translatable

## 13. Performance

- Under 10 ms from playing a note to hearing it, in normal mode with a suitable audio interface and buffer size
- Eco, normal and high quality modes, plus a separate quality setting for export
- Processor load shown per unit
- Normal mode runs a full rig with one amp on a mid-range 4 to 6 core laptop from the last 5 or 6 years

## 14. Delivery

- Linux: AUR package and portable archive
- Windows: installer **(proposed)**
- Source code under GPLv3

## 15. Milestones (proposed)

Each milestone ends with something playable.

| Milestone | Contents |
|---|---|
| M1: First sound | Standalone, 1 amp, 1 cabinet, IR loading, about 5 effects, tuner |
| M2: Plugin | VST3, LV2 on Linux, shared presets, undo, browser with categories and tags |
| M3: Real rigs | Splits, stereo, movable microphones, NAM loading, scenes, quality modes |
| More sounds | Hard-clip distortion, fuzz, clean boost, chorus, phaser, tremolo, compressor and a high-gain amp |
| M4: Record and practise | Sessions, takes, reamping, looper, metronome, backing tracks, live output |
| M5: Deep customization | Amp builder, component swapping, modulators, graph view, variations |
| M6: Capture | In-app recording and local training of captures |
| Redesign | A new look for the whole interface, once the core functions work. Until then the interface is a prototype |
| 1.0 | Full content targets, curated presets, packaging and polish |

## 16. Later and out of scope

**After 1.0:** MIDI foot controllers and expression pedals.

**Not planned:** hosting third-party plugins, full DAW features, an online preset library, accounts, tracking, update checks, acoustic guitar tools, dual instrument input, drum patterns, A/B compare, CLAP.
