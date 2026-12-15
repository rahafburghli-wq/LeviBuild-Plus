# LeviBuild+

**An Android-only multi-block building LeviPack for Minecraft Bedrock and LeviLauncher.**

LeviBuild+ is an original Bedrock implementation inspired by the shape-building workflow of Java mods such as Effortless Building. Its Android Builder opens as a translucent, touch-driven radial shape wheel with a focused control panel for fill style and anchor points. Pick a tool, mark the dimensions, and inspect the preview.

## Target

- **Platform:** Android ARM64 only.
- **Loader:** LeviLauncher / Preloader Android native-mod API.
- **Minecraft:** 1.26.70 is the requested target. Final compatibility must still be verified on the exact game/launcher instance.
- **Package:** `.levipack`.

There is no Windows or LeviLamina target in this repository.

## Feature plan

- Line, wall, floor, cube, circle, cylinder and sphere tools.
- Filled and hollow modes where applicable.
- Touch-first radial shape wheel with seven tappable shape sectors.
- Clean dark-and-green Builder panel with Filled/Hollow controls, anchor status, close action and a shortcut to advanced settings.
- Preview / clear workflow with floating Build, A, B and Clear touch buttons.
- Mirror and repeat/array building.
- Replace filters and block palette randomizer.
- Survival inventory accounting; no free block generation.
- Undo/redo for changes made by LeviBuild+.
- Configurable per-action block limits.

## Project status

**In the repository:** a C++20 shape-coordinate generator and tests; an Android Preloader lifecycle entry point; a LeviLauncher Mod Menu settings module; default config files; and an Android ARM64 GitHub Actions package workflow.

**Implemented but not yet device-verified:** a custom touch-driven radial Builder overlay, the grouped Preloader V2 settings panel, styled floating shortcuts, and an Android world-render hook for a wireframe shape preview. It uses dynamically resolved runtime signatures and refuses to install if required signatures are missing.

**Still under development:** verified 1.26.70 runtime compatibility, actual Bedrock block placement, inventory transactions, undo/redo integration, and real-device visual testing. The preview code is a development milestone, not a finished building release. The current native module is a loading/configuration shell plus geometry core, not yet a working automatic builder. Do not treat an artifact as a finished feature release until those parts are implemented and tested.

## Build and test the geometry core

Requires CMake 3.20+ and a C++20 compiler.

```sh
cmake -S core -B build
cmake --build build --config Release
ctest --test-dir build --output-on-failure
```

## Android ARM64 package

The `Android ARM64 LeviPack` workflow builds the native library with the Android NDK, packages it with `manifest.json` and the default config, then uploads a `.levipack` workflow artifact. It can be started from the GitHub Actions tab with **Run workflow**.

The package target is `arm64-v8a`. A successful CI build confirms compilation and packaging, not that in-game building hooks are complete or that every 1.26.70 instance is compatible.

## Layout

- `core/` — platform-independent block-coordinate geometry and tests.
- `platform/android/` — Android lifecycle entry point and integration notes.
- `config/` — default settings packaged with the mod.
- `docs/` — feature scope, architecture and safety rules.
- `.github/workflows/` — automated tests and Android package build.

## Multiplayer and safety

A preview is not permission to change a multiplayer world. Placement must respect server permissions, claims, protected regions and inventory rules. The first in-game milestone should be tested in a disposable local world. Oversized operations must be rejected with a clear message, not silently truncated.

## License

Original code in this repository is licensed under the MIT License. See [LICENSE](LICENSE).
