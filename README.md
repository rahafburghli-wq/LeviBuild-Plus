# LeviBuild+

**An Android-only multi-block building LeviPack for Minecraft Bedrock and LeviLauncher.**

LeviBuild+ is an original Bedrock implementation inspired by the fast shape-building workflow of Java mods such as Effortless Building. Pick a tool, mark the dimensions, inspect a preview, then confirm placement.

## Target

- **Platform:** Android ARM64 only.
- **Loader:** LeviLauncher / LeviPack.
- **Minecraft:** 1.26.70 target, subject to confirming the exact runtime and loader API used for the build.
- **Device testing:** Must include real-device testing on Android. A desktop unit test is not proof that the LeviPack loads in-game.

There is no Windows or LeviLamina target in this repository.

## Feature plan

- Line, wall, floor, cube, circle, cylinder and sphere tools.
- Filled and hollow modes where applicable.
- Touch-first selection and a clear preview / confirm / cancel flow.
- Mirror and repeat/array building.
- Replace filters and block palette randomizer.
- Survival inventory accounting; no free block generation.
- Undo/redo for changes made by LeviBuild+.
- Configurable per-action block limits.

## Repository status

**Implemented:** a platform-independent C++20 shape-coordinate generator, a small unit-test suite, CMake build files, and Android integration notes.

**Not implemented yet:** the LeviLauncher lifecycle entry point, in-game touch UI, Minecraft world preview renderer, block-placement adapter, inventory integration, undo/redo integration, or a compiled `.levipack`. The current repository is a development foundation, not an installable mod.

## Build and test the core

Requires CMake 3.20+ and a C++20 compiler.

```sh
cmake -S core -B build
cmake --build build --config Release
ctest --test-dir build --output-on-failure
```

## Layout

- `core/` — platform-independent geometry and tests.
- `platform/android/` — Android ARM64 / LeviLauncher integration plan.
- `docs/` — feature scope, architecture and safety rules.
- `.github/workflows/` — automated core build and tests.

## Multiplayer and safety

A preview is not permission to change a multiplayer world. Placement must respect server permissions, claims, protected regions and inventory rules. The first in-game milestone should be tested in a disposable local world. Oversized operations must be rejected with a clear message, not silently truncated.

## License

Original code in this repository is licensed under the MIT License. See [LICENSE](LICENSE).
