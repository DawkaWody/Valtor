# Third-party libraries

| Library | Version | Licence | Used for |
|---|---|---|---|
| [JUCE](https://github.com/juce-framework/JUCE) | 9.0.7 | AGPL-3.0 | Plugin formats, audio devices, interface |
| [nlohmann/json](https://github.com/nlohmann/json) | 3.12.0 | MIT | Rig and preset files |
| [NeuralAmpModelerCore](https://github.com/sdatkinson/NeuralAmpModelerCore) | 0.6.2 | MIT | Playing neural captures |
| [Eigen](https://gitlab.com/libeigen/eigen) | 5.0.1 | MPL-2.0, small parts Apache-2.0 and BSD | Matrix calculations of NeuralAmpModelerCore |
| [Catch2](https://github.com/catchorg/Catch2) | 3.16.1 | BSL-1.0 | Tests only, not shipped |

JUCE bundles further libraries, such as the VST3 SDK and the ASIO headers. Their licences are listed in JUCE's own `LICENSE.md`.
