# Valtor: Decisions

Status: concept phase, 2026-12-23. The choices come from the concept interview. The "Consequence" notes are analysis added afterwards. Features are described in [FEATURES.md](FEATURES.md).

## Product

| # | Decision | Alternatives considered | Consequence |
|---|---|---|---|
| 1 | Free and open source | Closed source, paid, personal tool | Code and bundled content must all be legally redistributable |
| 2 | GPLv3 | AGPLv3, permissive (MIT), decide with framework | Most open-source audio code can be reused. JUCE is AGPLv3, so released builds also carry AGPLv3 terms (see 36) |
| 3 | Linux and Windows | n/a (original requirement) | macOS is not a target |
| 4 | Fully offline | Optional update check, online preset library | Users learn about updates from their package manager or the project page |
| 5 | Electric guitar and bass | Guitar only, adding acoustic | Bass needs its own amps, cabinets and clean blend options |
| 6 | English, translatable | English and Polish, English only | Interface text must be separate from code from the start |

## Use and integration

| # | Decision | Alternatives considered | Consequence |
|---|---|---|---|
| 7 | Works as a plugin and routes live sound to other programs | Plugin only, hosting other plugins | "Used as a DAW in other programs" means running inside a DAW |
| 8 | VST3 on both systems, LV2 on Linux only | LV2 on Windows; CLAP was offered and not chosen | Covers most DAWs; CLAP could be reconsidered if the framework makes it cheap |
| 9 | Native routing with guided setup | Own virtual device, Linux only | Avoids a signed Windows driver, but Windows users must install a virtual cable |
| 10 | One preset library for both versions | Separate libraries | Standalone and plugin must share one engine and preset format |
| 11 | AUR package and portable archive on Linux | Flatpak, deb and rpm | Other distributions rely on the archive |

## Sound

| # | Decision | Alternatives considered | Consequence |
|---|---|---|---|
| 12 | Hybrid engine: circuit modelling, neural captures and IRs | Modelling only, captures first | Working knobs and realistic captures, but two technologies to maintain |
| 13 | Amps can be built from sections | Front panel only, component swapping only | Amp sections must be modelled as separate, compatible parts |
| 14 | Movable microphones plus user IRs | IR files only, fixed cabinets | Needs measurements at many positions, or a cabinet model |
| 15 | In-app capture of amps and pedals in 1.0 | Load only, capture later | Needs an offline training system on both platforms |
| 16 | Local training, GPU optional | Companion tool, export to other tools | Training without a GPU may be slow; it must not disturb live audio |
| 17 | No blending between captured knob positions | Offered and not chosen | A capture is one fixed setting |
| 18 | Mono in, stereo out | Stereo or dual input | Simpler input handling |
| 19 | User-selectable quality | Latency first, quality first | Every unit must work in several quality levels |

## Experience

| # | Decision | Alternatives considered | Consequence |
|---|---|---|---|
| 20 | Chain with splits, plus graph view | Linear chain, splits only, graph only | Some graphs may not fit the chain view, so a fallback display is needed |
| 21 | Descriptive names with a circuit hint | Descriptive only, invented names | Avoid brand names and trademarks in unit names |
| 22 | Category tree with tags | Type only, rig position | Tags need a fixed vocabulary to stay useful |
| 23 | Small curated preset set, with file sharing | Own presets only, no sharing | Avoids the "hundreds of presets" problem |
| 24 | Modern look with gear feel | Realistic gear, minimal | No photo-like artwork per unit |
| 25 | Resizable window with focus view | All units visible, switchable views | No dedicated performance view |
| 26 | Undo and redo, no A/B compare | Both, neither | None |

## Recording and control

| # | Decision | Alternatives considered | Consequence |
|---|---|---|---|
| 27 | Recorder with practice tools | Simple recorder, light multitrack, full DAW | Mixing happens in a real DAW |
| 28 | Takes store dry, wet and rig | Without rig, wet only | Tone can be changed later; files are larger |
| 29 | Sessions with takes | Flat list | Needs a session format |
| 30 | Scenes and modulators | Keyboard shortcuts were offered and not chosen | Scenes must preload to switch without gaps |
| 31 | MIDI after 1.0 | In 1.0, never | See risk 3 |

## Scope

| # | Decision | Alternatives considered | Consequence |
|---|---|---|---|
| 32 | Large 1.0: about 10 amps, 20 cabinets, 50+ effects | Small, medium | Long road to 1.0 |
| 33 | Usable milestones along the way | Public 0.x versions, capture after 1.0, all at once | Milestone builds are not promised as public releases |

## Technical targets

| # | Decision | Alternatives considered | Consequence |
|---|---|---|---|
| 34 | Under 10 ms from note to sound at normal quality | None discussed | Includes the audio interface and buffers, so little time is left for processing delay |
| 35 | ASIO on Windows, with WASAPI as fallback | ASIO only | Works without an ASIO driver, but the 10 ms target may not be met on WASAPI. The ASIO SDK has a GPLv3 option and the VST3 SDK (3.8 and later) is MIT, so both fit decision 2. Using the ASIO or VST names and logos must follow Steinberg's trademark rules |

## Technology and structure

Details are in [TECH.md](TECH.md) and [APP_STRUCTURE.md](APP_STRUCTURE.md).

| # | Decision | Alternatives considered | Consequence |
|---|---|---|---|
| 36 | JUCE 9 with C++ | DPF, Rust (nice-plug) | One framework for all formats. Chosen as JUCE 8; 9 is the current version with the same licence |
| 37 | Interface drawn with JUCE | Web interface | One language, no embedded browser |
| 38 | Capture training as an optional add-on | Bundled, own C++ trainer | Small main download; users install the add-on separately |
| 39 | Modelling detail chosen per unit | Detailed everywhere, simplified everywhere | Effort goes where it is most audible |
| 40 | One repository with separate modules | One codebase, several repositories | Engine is independent of JUCE and testable alone |
| 41 | GitHub with automatic builds | Codeberg or GitLab, local only | Linux and Windows are checked on every change |
| 42 | Claude writes most of the code | User writes C++ | Strong automated tests and documentation are required |
| 43 | Windows tested on the user's own machine | Virtual machine, automatic builds only | ASIO and latency can be tested on real hardware |
| 44 | First amp is a clean one | Crunch or high-gain amp | Chosen by the user. It also shows the effects clearly |
| 45 | JUCE's WASAPI low latency mode is not offered | Offer every mode | It played loud distorted noise on the user's UCG102, cause unknown. On that device exclusive mode ran cleanly at 144 samples with 13 ms, which the user accepts although the target is 10 ms. ASIO4ALL still crackles there |
| 46 | The current interface is a prototype, redesigned after the core functions | Polish it along the way | Chosen by the user, who finds it not yet inviting to use |
| 47 | 128 automation slots, assigned with a button on each unit | Fixed list per unit, right-click menu | As proposed in APP_STRUCTURE.md. A button is easier to find and works from the keyboard |
| 48 | Presets don't change the input and output level | Store the levels too | Those belong to the guitar and speakers, not to the sound |
| 49 | Two built-in presets for now, one clean and one overdriven | Six presets | The user found six too similar while there are few effects. More follow with more units |
| 50 | Microphones are moved with a few filters and short echoes instead of new impulse responses | Build responses on another thread and hand them over | No extra thread, nothing to hand over, and a DAW's fast export matches live playing exactly. The first cabinet is a model, so nothing measured is lost. Recorded cabinets will need another way |
| 51 | Moving a microphone keeps the loudness the same | Quieter with distance, as in reality | Places can be compared fairly. Each microphone has its own level knob |
| 52 | Splits have two paths and can't be nested | Free graph at once | Enough for two amps or a wet/dry rig. The graph view of M5 can replace the shape later |
| 53 | Paths start at -6 dB, and an empty path passes the sound through | 0 dB, silent empty path | A new split doesn't change the sound or its level, and a dry path needs no units |
| 54 | Panning keeps the total power equal, 3 dB louder on one side when fully panned | Turning the other side down | Paths don't get quieter as they move apart |
| 55 | Removing a path removes its units, and the other path joins the chain | Putting all units in series | Two amps in series would be very loud. Undo brings the path back |
| 56 | Captures play with NeuralAmpModelerCore and Eigen, compiled for every 64-bit x86 processor | Compile for processors with AVX2 | The user approved the libraries. AVX2 would take about a third off the load, but the plugin would crash on processors without it |
| 57 | Only WaveNet and LSTM captures play, without extra filters between their layers | Accept everything the library loads | ConvNet allocates memory while playing. Of captures with several sizes, the largest is used. All common captures are covered |
| 58 | Captures with a stated loudness are matched to -24 dB | -18 dB, as in the NAM plugin | Closer to the level of Valtor's own amps. Captures that state none play as they are |
| 59 | A rig has 8 scenes, and an empty one starts as a copy of the scene that plays | Free number, 8 equal scenes from the start | Fixed for the DAW. Pressing an unused number never changes the sound, so it's safe while playing |
| 60 | Edits belong to the scene that plays and are kept at once | Discard or store them by hand | Nothing to remember or lose. Undo takes back mistakes |
| 61 | Units, their order and files belong to all scenes. A new unit is on in all of them | On only in the scene that plays | One rule, and replacing an amp leaves no scene without one |
| 62 | A knob or switch assigned to the DAW has the same value in all scenes | Scenes and DAW both move it | Two masters would fight, and an export could differ from playing |
| 63 | The DAW can't select an empty scene. The one before plays on | Fill it | The audio thread never changes the rig |
| 64 | Switching a scene is no undo step, but undo returns to the scene of the edit | Undo switches too, or undo without showing where | The user sees what undo changed |
| 65 | Presets and projects contain all scenes and open in the scene they were saved in | Always open the first | The sound is the one that was saved |
| 66 | Delay and reverb ring out whenever they are switched off, with the settings they were played with | Cut off, or a switch for it | Expected when changing scenes. One behaviour is easier to learn |
| 67 | Eco, Normal and High run distorting circuits at 2, 4 and 8 times the sample rate. Everything else is the same in all modes | Also shorten cabinets and reverbs in Eco | Normal is exactly the sound the user approved. Units that wouldn't sound better or cost clearly less don't pretend to have modes. Captures can't be scaled, and the interface says so |
| 68 | The quality belongs to the computer, in `quality.json` with the settings. Presets and DAW projects neither store nor change it | Store it in the project | A project from a fast computer doesn't overload a slow one, but may sound slightly different there. All copies in one DAW follow a change at once, other programs when they start |
| 69 | All modes report the same delay, none for oversampling, as before. High is really half a sample later than Normal in each distorting unit | Linear filters with a long, reported delay in High | A change of mode never makes the DAW realign its tracks, and paths stay aligned to within half a sample per unit |
| 70 | A new quality is prepared unheard for 0.15 s and then fades in, inside each unit | Build a new rig and fade out and in | No gap in the sound, and echoes ring on. Both circuits run for that moment |
| 71 | Exports in a DAW can have their own quality. At first, they sound the same as playing | High for every export | No surprises after an export. It relies on the DAW saying that it exports, which some don't. The app has no export yet |
| 72 | Eight more sounds come before recording and practice (M4) | M4 straight away | The user found presets too alike with so few units |
| 73 | The high-gain amp oversamples twice as far as other units | The same factors everywhere | High gain is where aliasing matters most. Differs from the general rule for quality modes |
| 74 | Chorus, phaser, tremolo and compressor switch off with the normal short fade | Ringing out like delay and reverb | They have no tail worth keeping |
| 75 | The compressor stops boosting very quiet sound | Boosting hiss, as the real circuit does | Less noise between notes |
| 76 | The clean boost ends at 20 dB, and boost and fuzz have extra tone knobs | Exactly the classic controls | Safer and more useful |
| 77 | The hard-clip distortion runs at 16 times the rate in high quality | 8 times, like the overdrive | Its many high harmonics left high quality hardly cleaner than normal |
| 78 | Takes are 32-bit float, about 2 GB per hour | 24-bit | A take can never clip and keeps every detail for changing the rig later |
| 79 | A take stores the rig from its start | Every knob move | Simple, and moves are still heard in the finished sound |
| 80 | Loops last up to 60 seconds, in memory reserved at the start | Unlimited | The audio thread never waits for memory. Costs 46 MB |
| 81 | Overdubs repeat as they were heard, without correcting the delay of the device | Shifting them | What the player heard is what they played to |
| 82 | A backing track is decoded into memory, up to 46 minutes | Reading while playing | Jumps and loops need no waiting. Costs about 23 MB a minute |
| 83 | Users connect Valtor to other programs themselves, with help in the app | Automatic routing | Valtor never changes the sound setup of the computer |
| 84 | The metronome and the open session share one tempo | A tempo for each | One number to set. Opening a session brings its tempo back |
| 85 | Signalsmith Stretch with Signalsmith Linear changes the speed and pitch of backing tracks. Approved by the user | Another library, or none | MIT licence, headers only, no allocation while playing, about 3% of a processor core |
| 86 | Speed goes from 50 to 150% and pitch up to 12 semitones each way, both in whole steps. A new file resets both | Finer steps | Whole steps keep loops exactly in time |
| 87 | At normal speed and pitch, a backing track bypasses the library | Always use it | The track stays exactly as it was recorded |
| 88 | A session stores where its backing track is, not a copy. Paths inside the session's folder are relative | Copying the track | Saves space, but a moved track has to be opened again |
| 89 | Sessions remember the loop, speed, pitch and volume of the track, but not the position. Choosing a track in a new session creates its folder | Also storing the position | Practice usually starts at the beginning or the loop |
| 90 | Amp parts are ordinary choices and knobs of a unit | A separate kind of data for amps | Scenes, undo, presets and automation work with them at once. The amps keep their approved sound until a part is changed |
| 91 | The cabinet stays a unit of its own, also with the amp builder | A cabinet inside each built amp | Cabinets, captures and impulse responses combine freely. A saved amp doesn't bring its cabinet |
| 92 | Modulators move knobs around the position they were set to, and are saved with the rig | Modulators that own the knob | Turning a knob by hand still works, and removing a modulator leaves the sound as it was set |
| 93 | The graph view comes after the other parts of M5 | All at once | It changes the shape that the other parts build on |
| 94 | The amp builder is one unit, `amp.custom`, with a choice of clean, crunch and high-gain preamps | A separate builder screen | It works in rigs, scenes and presets like any other amp |
| 95 | A swapped part is heard after about 0.17 seconds | Switching at once | The new circuit settles before it fades in, so nothing clicks. Meanwhile the amp takes twice the processor time |
| 96 | Swapping parts keeps the level roughly the same, and small power tubes lose less power than real ones | True levels | Parts can be compared by their sound. Real tubes of low gain would be over 20 dB quieter |
| 97 | A saved amp is a small file with the unit and its values in the scene that was playing. It leaves out the cabinet and the other scenes | Saving amps as presets | It can be added to any rig like a unit |
| 98 | Diodes are an ordinary choice in the overdrive and the distortion, and change within 20 ms | A pedal for each diode | Same circuit, so one unit is enough |
| 99 | All scenes share the modulators and what they move. A rig has up to 8, each with up to 16 knobs | Modulators for each scene | Easier to follow. A scene can still turn the knob that is moved |
| 100 | Waves and step patterns move a knob both ways around its setting, playing strength only in one direction | One rule for all | Matches how such effects are usually heard |
| 101 | In the app, modulators follow the tempo of the metronome, even when it is silent. Exported takes start on a beat | A tempo of their own | One tempo for everything |
| 102 | Variations are random within limits and checked by playing a test riff through a copy of the rig | Guided by tags, or plain random | Works for every unit, and each variation is about as loud as the original. Takes about a second, more for large rigs |
| 103 | Saving while listening to a variation stores the original. Recorded takes store what is heard | Storing the variation | Nothing is lost before the user decides to keep one |
| 104 | Variations never exchange the preamp of an amp, and levels are only used to match the loudness | Changing everything | Another preamp would be another amp |

## Risks

1. **Scope.** Large content, an amp builder and in-app capture together are the main threat to finishing. If time runs short, moving capture creation after 1.0 is the cleanest cut, because loading captures would still work.
2. **Content rights.** Cabinet measurements, IRs, captures and presets need licences that allow redistribution, or must be recorded for the project.
3. **Hands-free use.** Without MIDI, the looper, wah and pitch bend are awkward to play live. Modulators, DAW automation, count-in and start-on-first-note only partly help.
4. **Latency.** Neural captures, parallel amps and high quality modes compete for the same processing time.
5. **Similarity to real gear.** Circuit hints must inform without implying endorsement by a brand.

## Open questions

### Before building the sound content
- Will cabinet data be recorded, sourced from open collections or modelled? The first cabinet is modelled for now, because no freely licensed recording of a full-size American open-back cabinet was found
- Which audio interface and real gear are available for testing captures?
- Which 10 amps, 20 cabinets and 50+ effects make the final list?

### Can wait
- Will milestone builds be shared publicly?
- What is the final list of tags?
- Is "Valtor" the final name, and is it free to use?
