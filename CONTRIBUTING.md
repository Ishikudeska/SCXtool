# Contributing to SCXtool

Thanks for your interest in helping. Bug reports, fixes, new enhancements and translations are all welcome. This page covers how to get set up, what a change needs before it can be merged, and where things live in the code.

## Reporting bugs and requesting features

Open an issue using the **Bug report** or **Feature request** template.

For bugs, please include:

- Your OS, the SCXtool version, and the game channel (LIVE, PTU, EPTU, HOTFIX or TECH-PREVIEW).
- Steps to reproduce the problem.
- The app log. Open the **Log** tab, filter it if you like, and export it.

If a string in the game looks wrong, include its localization key (shown in the String Editor) and what you expected it to say.

## Setting up a build

You need:

- Qt 6.8 or newer (Core, Gui, Network, Concurrent, Qml, Quick, QuickControls2, Test, QuickTest)
- CMake 3.25 or newer and Ninja
- A C++23 compiler

CMake downloads and builds zstd, zlib and pugixml itself.

The presets in `CMakePresets.json` expect Qt 6.12 with MinGW 13.1 under `C:\Qt`, which is also what CI uses:

```sh
cmake --preset mingw-debug
cmake --build --preset mingw-debug
ctest --preset mingw-debug
```

On Linux, use the `linux-debug` preset with `CMAKE_PREFIX_PATH` pointing at your Qt install. On other platforms, configure with CMake and point `CMAKE_PREFIX_PATH` at your Qt install. To speed up builds, put LLVM's `ld.lld` on your PATH and Debug builds link with it automatically. You can also use ccache by setting `CMAKE_CXX_COMPILER_LAUNCHER=ccache` and `CMAKE_C_COMPILER_LAUNCHER=ccache` in your environment before configuring.

## Before you open a pull request

CI runs these checks on every push and on pull requests from forks, on Windows and Linux. Running them locally first saves a round trip.

1. **Formatting.** C++ is formatted with the repo's `.clang-format`, using **clang-format 22.1.8** (the version that ships with Qt Creator). Other versions lay some code out differently and will fail the check.

   ```sh
   pipx run --spec clang-format==22.1.8 clang-format -i <files>
   ```

2. **No warnings.** The code builds warning-free in both Debug and Release, and CI treats warnings as errors:

   ```sh
   cmake --preset mingw-debug -DSC_WARNINGS_AS_ERRORS=ON
   cmake --build --preset mingw-debug
   ```

   Release (`mingw-release`) is checked too, because `-O2` turns on warnings that a Debug build doesn't report.

3. **QML lint.**

   ```sh
   cmake --build --preset mingw-debug --target all_qmllint
   ```

4. **Tests.**

   ```sh
   ctest --preset mingw-debug
   ```

   This includes `app_smoke`, which starts the app with `--smoke-test` and fails if the QML doesn't load.

5. **UI text keys**, if you touched any UI text (see [Translations](#translations)):

   ```sh
   python tools/i18n/check_keys.py
   ```

   It fails if the code uses a key that `english/ui.json` doesn't have, if a language file has a key that English and the tour don't, or if a translation's `{placeholders}` differ from the English ones. It also reports how many strings each language is missing; those show in English until someone translates them, and they don't fail the check.

## Pull requests

- Branch from `main` and open your pull request against `main`.
- Keep each pull request to one change. A new feature and an unrelated cleanup should be two pull requests.
- Describe what changed and why. For UI changes, add a screenshot.
- Commit messages are a short, capitalized summary in the imperative, for example `Show reputation and blueprint rewards on missions`. Add a body when the reason for the change isn't obvious from the summary.
- Don't mix reformatting with real changes. If a commit only reformats code, add its hash to `.git-blame-ignore-revs`. To have local `git blame` skip those commits, run this once:

  ```sh
  git config blame.ignoreRevsFile .git-blame-ignore-revs
  ```

## Where things live

| Path | What it holds |
|---|---|
| `src/engine/` | Reading `Data.p4k`, CryXML and DataForge (a port of unp4k / unforge). |
| `src/core/` | Everything that isn't UI: enhancement generation, merging, applying to the game, blueprints, missions, loadouts, settings. |
| `src/app/` | Qt controllers and models, plus the QML interface in `src/app/qml/`. |
| `tests/engine`, `tests/core`, `tests/app` | Qt Test unit tests for each layer. |
| `tests/fixtures/` | Sample inputs and expected outputs the unit tests compare against. |
| `resources/languages/` | UI translations, and `sources.json` for the community `global.ini` downloads. |
| `resources/patches/` | Workarounds for known bugs in CIG's game data. |
| `tools/` | Command-line tools for development, plus the i18n helper scripts. |

The [wiki](../../wiki) explains how the app works and has notes for each source folder.

## Writing code

- Keep `engine` free of app and UI code, and keep `core` free of UI code. Logic in `core` should be testable without the interface.
- Follow the style of the code around you. clang-format takes care of layout.
- Comment the *why* when the code can't show it, such as a quirk of CIG's data, where a formula comes from, or a rule a value has to follow. Don't restate what the code does. The wiki's [source notes](../../wiki/Notes) explain each folder in more depth; update a note when you change the code it describes.
- Add or update tests for what you change. Tests use Qt Test and are registered in the folder's `CMakeLists.txt` with `sc_add_test`. Small sample inputs go in `tests/fixtures/`.

### Changing generated text

`tests/fixtures/generator_calls.json` and `tests/fixtures/tag_builder.json` record the arguments and expected result of each enhancement and tag function, and the unit tests check the code against them. If your change makes the generated text different on purpose, update the expected `result` values in the fixture in the same pull request, and say in the description what changed and why.

### Game data patches

When CIG's data has a bug that breaks generated text, such as a contract that points at the wrong description, fix it with a patch file under `resources/patches/`. Don't special-case it in C++. Patches are reapplied on every regeneration and can be deleted once CIG fixes the data.

## Translations

UI text lives in `resources/languages/<language>/ui.json`. English (`resources/languages/english/ui.json`) is the source.

- **Adding UI text in code:** use a dotted key (`qsTr("section.key")` in QML, `tr("section.key")` in C++). Add the English text with `python tools/i18n/add_keys.py strings.json`, then run `python tools/i18n/check_keys.py` to check that no keys are missing.
- **Translating:** every entry has an `ht` field (human translation) and an `at` field (machine fallback). Fill in `ht`. To find strings that still need a human translator, search the language file for `"ht": ""`. Leave `at` as it is.
- **Before a release:** run `python tools/i18n/check_keys.py --strict`. It lists every string a language still has no translation for at all, and fails until each one has at least an `at` fallback.

[`resources/languages/TRANSLATIONS.md`](resources/languages/TRANSLATIONS.md) has the full details.

## License

SCXtool is licensed under the Apache License 2.0. By submitting a contribution, you agree that it is licensed under the same terms, as described in section 5 of the [LICENSE](LICENSE).
