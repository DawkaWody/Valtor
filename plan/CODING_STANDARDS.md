# Valtor: Coding standards

These rules apply to all code in the repository. **Must** rules have no exceptions without a comment that says why. Rules marked ⚙ are enforced by a tool, so nobody needs to check them by hand.

Related: [APP_STRUCTURE.md](APP_STRUCTURE.md), [TECH.md](TECH.md)

## 1. Principles

1. **Readable first.** Write for someone seeing the file for the first time.
2. **Small pieces.** One class or function has one job.
3. **Only what is needed now.** No settings, layers or helpers for a future that may not come.
4. **Tested behaviour.** A change is finished when a test would notice it breaking.
5. **The audio thread is sacred.** A late buffer is an audible click.

## 2. Formatting ⚙

`clang-format` decides all C++ layout. Never format by hand or argue with it.

- 4 spaces, 100 columns, braces on the same line and never left out
- `float* data`, not `float *data`
- Includes in three groups: project, third-party libraries, standard library. A `.cpp` file includes its own header first

## 3. Naming ⚙

| Item | Style | Example |
|---|---|---|
| Class, struct, enum, file | `PascalCase` | `SmoothedValue`, `SmoothedValue.h` |
| Function, variable, member, constant, enum value | `camelCase` | `takePeak`, `maximumBlockSize` |
| Namespace, folder | lower case | `valtor::engine`, `engine/dsp` |
| Macro (avoid) | `UPPER_CASE` with prefix | `VALTOR_VERSION` |
| Test file | Name plus `Tests` | `SmoothedValueTests.cpp` |

- Use full words: `sampleRate`, not `sr`. Accepted short forms: `dsp`, `eq`, `db`, `ms`, `id`, `ui`, `ir`.
- Put the unit in the name when the type doesn't show it: `delayMs`, `levelDb`, `latencySamples`.
- Booleans read as statements: `isBypassed`, `hasEditor`, `shouldBeOn`.
- Functions that do something start with a verb. Getters are named after what they return, without `get`, unless they override a JUCE function.
- No prefixes or suffixes for members (`m_`, `_`).

## 4. Files and modules

- One main class per file pair, named after it.
- Headers start with `#pragma once` and include everything they use.
- Include from the repository root: `#include "engine/core/Unit.h"`.
- Namespaces follow the module: `valtor::engine`, `valtor::model`, `valtor::ui`, `valtor::plugin`, `valtor::standalone`.
- Helpers used by one `.cpp` file go in an unnamed namespace at its top.
- `using namespace` is allowed only inside test files.
- Dependencies point one way: `standalone` → `plugin` → `ui` → `model` → `engine`.
- `engine` and `model` **must not** use JUCE ⚙ (they don't link it, so including it fails).

**Size guides.** Going over is a signal to split, not an error: functions about 40 lines, files about 300, parameters 4, nesting 3 levels.

## 5. C++ use

- C++20. Warnings are errors ⚙.
- Ownership is visible: values first, then `std::unique_ptr`. Raw pointers and references never own. `new` only where a JUCE function takes ownership at once.
- `const` wherever possible ⚙. Mark functions whose result matters `[[nodiscard]]` ⚙.
- `constexpr` names instead of unexplained numbers. `0`, `1`, `2` and well-known formulas are fine.
- `enum class` for choices. A plain `enum` inside a class is allowed for parameter positions.
- Pass small values by value, larger ones by `const&`, sequences by `std::span`, text by `std::string_view`.
- Designated initialisers for structs with several fields: `{.minimum = -60.0F, .maximum = 12.0F}`.
- `static_cast`, never C-style casts. Say why whenever `reinterpret_cast` or `const_cast` is needed.
- `auto` when the type is obvious from the line or irrelevant. Spell it out when it helps the reader.
- Prefer early returns to nested `if` blocks.
- No global variables that change. No macros when a function or constant will do.

### Errors

| Situation | Use |
|---|---|
| A value may be missing or a file may be damaged | `std::optional`, or a result type when the reason matters |
| A programming mistake | `assert` in `engine` and `model`, `jassert` elsewhere |
| A setup failure that can't be handled locally | Exception, never on the audio thread |
| Something the user can fix | A clear message in the interface |

Data from outside, such as presets, DAW projects, IRs and captures, is never trusted: check it, clamp it and keep the current sound if it is unusable.

## 6. Audio thread

Everything reached from `process()` **must**:

- be `noexcept`
- never allocate or free memory, wait for a lock, read or write files, log, or throw
- take a predictable amount of time
- accept any block size from 0 up to the prepared maximum
- never produce NaN or infinity, whatever the settings

Also:

- Reserve all memory in `prepare()`.
- Smooth every change that could click.
- Other threads communicate through lock-free atomics or a lock-free queue. Say in a comment which thread calls each side.
- Use `std::memory_order_relaxed` only for independent values such as meters and knob positions. Anything that publishes other data needs release and acquire.
- Internal audio is `float`. Use `double` inside filters or circuits that need the precision.

## 7. Units (amps, pedals, effects)

To add one:

1. Create `engine/units/<category>/<Name>Unit.h` and `.cpp`, deriving from `Unit`.
2. Write its `UnitDescription`: ID, plain name, category, tags, sound hint and circuit hint.
3. Add it to `engine/units/UnitRegistry.cpp`. This turns on the shared contract tests.
4. Add tests for what makes this unit special.
5. Listen to it.

Rules:

- IDs look like `drive.midPushOverdrive`. After the first release they **must not** change or be reused.
- Names describe the sound and never use brand or product names. Hints may say what kind of circuit inspired the unit.
- Cite the source of a circuit or algorithm in a comment, with its licence if code was adapted.
- Report added delay through `latencySamples()`.

## 8. Interface

- Colours come only from `ui/theme/Colours.h`.
- Every visible text goes through `TRANS("...")`. Unit descriptions are translated where they are shown.
- Interface code never processes audio and never blocks on files or devices.
- Positions are calculated in `resized()` from named constants, and must work from the minimum window size up.
- Every control has a title for screen readers and works from the keyboard.
- Remove listeners in the destructor of the class that added them.

## 9. Comments and documentation

- `///` on every class, and on functions whose behaviour isn't obvious from the name.
- Comments explain **why**, or something the code can't say. Delete comments that repeat the code.
- No commented-out code. Git remembers it.
- `TODO` needs an issue number: `// TODO(#12): ...`
- When a decision in `plan/` changes, update the document in the same change.
- British spelling in our own names and text (`colour`), matching JUCE.

## 10. Tests

### Kinds

| Kind | Location | Checks | Available |
|---|---|---|---|
| Unit | `tests/unit/` | One engine or model class, without JUCE | Yes |
| Contract | `tests/unit/engine/UnitContractTests.cpp` | Rules shared by every unit | Yes |
| App | `tests/app/` | Processor, saved state, editor | Yes |
| Compatibility | Tagged `[compatibility]` | Old files still load | Yes |
| Plugin | CI, with pluginval | VST3 behaviour in a host | Yes |
| Sound | `tests/sound/` | Output matches an approved reference | From the first coloured unit |
| Performance | `tests/performance/` | Processing time per unit stays within its limit | From the first heavy unit |

### Rules

- New behaviour comes with tests in the same change. A bug fix starts with a test that fails without it.
- Test names are full sentences about behaviour: `"SignalPath averages a stereo input to mono"`.
- Each test has three parts separated by blank lines: prepare, act, check. It covers one behaviour.
- Test through the public interface, never private details.
- Compare decimals with a stated tolerance (`WithinAbs`), unless exact equality is the point.
- Tests are repeatable: fixed random seeds, no real time, network, audio device or dependence on order.
- Audio code is tested with `AllocationGuard`, silence, extreme settings and several sample rates.
- A normal unit test takes milliseconds. Slow ones are tagged `[slow]`.
- A failed `jassert` fails the app tests. Don't silence it ⚙
- Never weaken, skip or delete a failing test to get a pass. Fix the cause, or change the test because the intended behaviour changed, and say so.
- Coverage is a hint for finding gaps, not a target.

### Sound references

- Keep them short (under 2 seconds), 48 kHz, 32-bit float WAV.
- Compare with a tolerance, because compilers round differently.
- **Only a person who has listened to both versions may approve a changed reference.**

## 11. File formats

- Every saved file has a `formatVersion`.
- A new version must still read all released older ones, with a compatibility test using a real old file as text.
- Missing values get defaults, out-of-range values are clamped, unknown fields are ignored, and newer versions are rejected with a clear message.
- Write to a temporary file first, then replace the original.

## 12. Third-party code and content

- Ask before adding a library. Prefer one we already have.
- Licences must be compatible with GPLv3.
- Pin version and checksum in `external/CMakeLists.txt`, and list it in `external/THIRD_PARTY.md`.
- List every IR, capture and sound in `content/LICENSES.md` with its source and licence.
- Never edit downloaded library code.
- Valtor makes no network connections.

## 13. CMake and Python

- CMake: targets only, no global flags apart from those in the top file. List source files by name. New libraries use `valtor_add_library`.
- Python (trainer): version 3.10 or newer, type hints on all functions, formatted and checked with Ruff, tested with pytest.

## 14. Git

- `main` always builds and passes. Work on short branches named `feature/...`, `fix/...` or `docs/...`.
- One commit contains one logical change, with its tests.
- Messages: an instruction of up to 72 characters (`Add tape delay unit`), a blank line, then why if it isn't obvious.
- Formatting-only changes get their own commit.
- Never commit build output, personal settings or secrets.

## 15. Done means

Run `scripts/check.sh`, then confirm:

- [ ] It builds without warnings and all tests pass ⚙
- [ ] Formatting and static analysis are clean ⚙
- [ ] New behaviour has tests that would fail without it
- [ ] Nothing new happens on the audio thread that section 6 forbids
- [ ] Names, comments and `plan/` documents are up to date
- [ ] Anything audible has been listened to, and anything visible has been looked at
- [ ] Anything not tested, such as Windows or real hardware, is stated openly
