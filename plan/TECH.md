# Valtor: Technology

Status: 2026-12-23. The build system and a basic app exist. Versions and licences marked ✓ were checked at their source on this date. Items marked **(proposed)** were not chosen explicitly.

Related: [FEATURES.md](FEATURES.md), [DECISIONS.md](DECISIONS.md), [APP_STRUCTURE.md](APP_STRUCTURE.md)

## 1. Overview

| Area | Choice | Licence |
|---|---|---|
| Language | C++20 (needed to build NAM Core) | n/a |
| Framework | JUCE 9 (9.0.7 ✓) | AGPLv3 ✓ |
| Interface | JUCE components with custom drawing | AGPLv3 ✓ |
| Neural captures, playback | NeuralAmpModelerCore (0.6.2 ✓) | MIT ✓ |
| Matrix calculations of NAM Core | Eigen (5.0.1 ✓) | MPL-2.0 ✓ |
| Neural captures, training | neural-amp-modeler (0.13.0 ✓), Python and PyTorch, optional add-on | MIT ✓ |
| Circuit simulation | chowdsp_wdf **(proposed)** | BSD-3-Clause ✓ |
| Speed and pitch of backing tracks | Signalsmith Stretch (1.4.0 ✓) with Signalsmith Linear (0.6.4 ✓) | MIT ✓ |
| Rig and preset files | nlohmann/json (3.12.0 ✓) | MIT ✓ |
| Tests | Catch2 (3.16.1 ✓) | BSL-1.0 ✓ |
| Plugin checks | pluginval (1.0.4 ✓) | GPLv3 ✓ |
| Build | CMake with Ninja; Visual Studio on Windows | n/a |
| Hosting and automatic builds | GitHub and GitHub Actions | n/a |

## 2. Why JUCE

It covers every required format and audio system in one framework: VST3, LV2, standalone, ASIO, WASAPI and JACK. DPF had no confirmed ASIO support, and the Rust option had no confirmed LV2 support.

JUCE 8 was the version offered in the interview. JUCE 9 is current and has the same licence, so the plan uses 9.

### Licence effect
- Valtor's own code stays **GPLv3**.
- JUCE is **AGPLv3**. The two licences explicitly allow being combined.
- The released app therefore also carries AGPLv3 terms for the JUCE part. This only adds a duty when a modified version is offered to users over a network.
- Keeping the sound engine free of JUCE lets the engine be reused under GPLv3 alone.

## 3. Platforms

| | Linux | Windows |
|---|---|---|
| Plugin formats | VST3, LV2 | VST3 |
| Standalone audio | JACK, which PipeWire provides | ASIO, WASAPI fallback |
| Live output | JACK/PipeWire ports | User-installed virtual cable |
| Compiler **(proposed)** | GCC or Clang | Visual Studio 2022 |
| Packages | AUR, portable archive | Installer |

- JACK and ASIO are off by default in JUCE and must be enabled. JUCE includes the ASIO headers.
- JUCE's Linux windows use X11. On Wayland desktops they run through XWayland, so scaling and plugin windows need testing early.

## 4. Sound engine

- Plain C++ library with no JUCE dependency
- 32-bit float between units, 64-bit inside circuits that need it **(proposed)**
- Mixed modelling:

| Approach | Used for |
|---|---|
| Circuit simulation | Drives, fuzzes, tone stacks, tube stages, power amp, wah |
| Simplified analog models | Phasers, chorus, tape and analog delay, compressors, optical tremolo |
| Standard digital processing | EQ, digital delay, reverbs, pitch, meters |
| Neural | NAM captures |
| Convolution | Cabinets and user IRs |

- Quality modes change how far amps and drives are oversampled. Neural captures cannot be scaled the same way, so their load must be shown clearly. Measured at 48 kHz on one core of an Intel i5-4690K (2014), for the preset "Singing Blues Lead" and for a loud note at 4186 Hz with the overdrive's drive and the amp's volume at 10:

| Mode | Oversampling | Load of the preset | Aliasing, overdrive | Aliasing, amp | Real delay per unit |
|---|---|---|---|---|---|
| Eco | 2 times | 4.6% | -24 dB | -39 dB | 3.7 samples |
| Normal | 4 times | 5.8% | -55 dB | -50 dB | 3.7 samples |
| High | 8 times | 8.2% | -74 dB | -62 dB | 4.1 samples |

- Aliasing is compared with the note. For low notes and clean sounds it is too quiet to hear in every mode. Eco is also up to 0.5 dB darker at 10 kHz
- The modern high-gain amp needs more, because four tube stages in a row multiply the harmonics. It runs at 4, 8 and 16 times the sample rate. At its default knobs, one channel takes 2.6%, 5.1% and 9.8% of the same core. At full gain the same high note aliases by -43, -54 and -70 dB, and the real delay is 3.7, 4.1 and 4.4 samples

### Real-time rules
The audio thread never allocates memory, waits for a lock, reads files or logs. Rigs, captures and IRs load on other threads and are swapped in when ready.

## 5. Latency budget

Target: under 10 ms from note to sound in normal mode. Estimate at 48 kHz:

| Part | 64-sample buffer | 128-sample buffer |
|---|---|---|
| Input and output buffers | 2.7 ms | 5.3 ms |
| Converters and driver (varies by interface) | 2 to 4 ms | 2 to 4 ms |
| Valtor's own delay, target | up to 1 ms | up to 0.7 ms |
| **Total** | **about 6 to 8 ms** | **about 8 to 10 ms** |

- Cabinet convolution must add no delay.
- Oversampling uses low-delay filters in every quality mode. Their delay, under 0.1 ms per unit, is not reported to the DAW.
- Pitch units need more time by nature. Their delay is shown on the unit, and they are exempt from the 1 ms target.

## 6. Neural captures

- **Playback:** NAM Core, built into the engine. Files are checked and their layout is written anew before the library sees it, because it reads past the end of damaged ones
- Captures play at the rate they were trained at. At other rates, the conversion adds 1.4 ms at 44.1 kHz and 0.7 ms at 96 kHz. At 48 kHz, the usual rate of captures, nothing is added
- Load on one core of an Intel i5-4690K (2014) at 48 kHz: about 18% for a standard capture and 10% for a full A2 one, for each channel
- **Training:** a separate add-on that the app starts, monitors and can cancel
- Training runs as its own low-priority process, so a crash or heavy load does not stop the app's audio
- Works on the CPU; a GPU is used when PyTorch supports it
- The add-on is downloaded by the user from the project page and installed from a file, because the app itself never uses the network

## 7. Files

| Data | Format **(proposed)** |
|---|---|
| Presets and rigs | JSON with a version number |
| Preset with IRs and captures | Zip bundle, `.valtor` |
| Session | Folder with JSON and audio files |
| Recorded takes | WAV with 32-bit float. Export as the same or as FLAC with 24 bits, which clips above 0 dB |
| Captures | `.nam` |
| Impulse responses | WAV |

## 8. Quality checks

Claude will write most of the code, so automated checks carry more weight than usual.

- Unit tests for every engine module
- Sound regression tests: process known input and compare with approved output
- Real-time safety checks that fail on memory allocation in the audio thread
- Performance tests with a limit for each unit
- pluginval on every VST3 build, and an LV2 validator on Linux
- Automatic builds on Linux and Windows for every change
- **By ear and by hand:** tone, feel, ASIO and latency, on your Linux and Windows machines

## 9. Early checks

These could change the plan, so they belong at the start of milestone M1 or M2.

1. JUCE window behaviour under Wayland/XWayland, standalone and inside Ardour
2. Round-trip latency on real hardware, on both systems
3. Load of one NAM capture plus effects on a mid-range laptop
4. Training time on CPU, and whether PyTorch supports your AMD Radeon RX 6600-series card on Linux and Windows
