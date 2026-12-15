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
- Build Shape action: place the selected shape in small batches using the block held in the main hand, restricted to local Creative worlds.
- Replace filters and block palette randomizer.
- Survival inventory accounting; no free block generation.
- Undo/redo for changes made by LeviBuild+.
- Configurable per-action block limits.

## Project status

**In the repository:** a C++20 shape-coordinate generator and tests; an Android Preloader lifecycle entry point; a LeviLauncher Mod Menu settings module; default config files; and an Android ARM64 GitHub Actions package workflow.

**Implemented in source but not yet device-verified:** a custom touch-driven radial Builder overlay, the grouped Preloader V2 settings panel, styled floating shortcuts, a deferred game-library loader, a 1.26.70.3-targeted wireframe preview hook, and a guarded local Creative-mode Build Shape queue. The builder reads the block held in the main hand and processes placement on the integrated server thread in small batches. It checks the block-source vtable before every batch and refuses remote-server or non-Creative placement.

**Still under development:** real-device validation on the exact Minecraft 1.26.70 / LeviLauncher combination, Survival inventory transactions, directional block-state rotation, undo/redo, and richer placement tools. The native package compiles in CI, but that is not proof that the in-game hooks work on every game binary. Treat this as a test build until the Android runtime is verified.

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

## Build safety and current limits

Build Shape is currently limited to local single-player / hosted worlds in Creative mode. Hold the block you want to place in your main hand, mark A and B, review the preview, then select **Build Shape** in the Builder settings. It places blocks in batches and cannot be undone. Remote servers, Survival inventory use, block-state rotation and undo/redo are not supported yet. Test only in a disposable Creative world first. A successful CI build does not replace in-game validation.

## License

Original code in this repository is licensed under the MIT License. See [LICENSE](LICENSE).
