# Third-party libraries

| Library | Version | Licence | Used for |
|---|---|---|---|
| [JUCE](https://github.com/juce-framework/JUCE) | 9.0.7 | AGPL-3.0 | Plugin formats, audio devices, interface |
| [nlohmann/json](https://github.com/nlohmann/json) | 3.12.0 | MIT | Rig and preset files |
| [NeuralAmpModelerCore](https://github.com/sdatkinson/NeuralAmpModelerCore) | 0.6.2 | MIT | Playing neural captures |
| [Eigen](https://gitlab.com/libeigen/eigen) | 5.0.1 | MPL-2.0, small parts Apache-2.0 and BSD | Matrix calculations of NeuralAmpModelerCore |
| [Signalsmith Stretch](https://github.com/Signalsmith-Audio/signalsmith-stretch) | 1.4.0 | MIT | Speed and pitch of backing tracks |
| [Signalsmith Linear](https://github.com/Signalsmith-Audio/linear) | 0.6.4 | MIT | Calculations of Signalsmith Stretch |
| [Catch2](https://github.com/catchorg/Catch2) | 3.16.1 | BSL-1.0 | Tests only, not shipped |

JUCE bundles further libraries, such as the VST3 SDK and the ASIO headers. Their licences are listed in JUCE's own `LICENSE.md`.

Backing tracks are read with codecs that are part of JUCE, so they add no library of their own:

| Codec | Version | Licence |
|---|---|---|
| WAV | JUCE's own | AGPL-3.0 |
| FLAC (libFLAC) | 1.5.0 | BSD-3-Clause |
| OGG Vorbis (libogg, libvorbis) | 1.3.6, 1.3.7 | BSD-3-Clause |
| MP3, reading only | JUCE's own | AGPL-3.0 |

The BSD licences require their notices to be included with released programs. The licensing programme for MP3 patents ended in 2017.
