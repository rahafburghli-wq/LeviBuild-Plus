# Android ARM64 / LeviLauncher

**Only target in this repository:** Android ARM64 LeviPack.

## Target checklist

- [ ] Verify the exact Minecraft 1.26.70 Android package/build.
- [ ] Verify the installed LeviLauncher version and its matching loader API.
- [ ] Add the correct C++ lifecycle mod entry point and manifest/package metadata.
- [ ] Add Android touch menu and input handling.
- [ ] Add selection tool and in-game preview renderer.
- [ ] Connect `core/` geometry to the game adapter.
- [ ] Implement permission-aware placement and Survival inventory accounting.
- [ ] Implement bounded undo/redo.
- [ ] Build an ARM64 `.levipack`.
- [ ] Test installation, world entry/exit, UI focus, repeated use and cleanup on a real Android device.

## Current status

The shared C++ geometry core is portable and can be compiled with an Android NDK toolchain, but this folder is not yet a working LeviLauncher mod. No Android binary or `.levipack` is included yet. Loader-specific function signatures must come from the exact target loader headers/example, not assumptions.
