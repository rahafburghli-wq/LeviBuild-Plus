# Android ARM64 / LeviLauncher

**Only target in this repository:** Android ARM64 native mod, packaged as a LeviPack and loaded through LeviLauncher's Preloader Android SDK. This project does not target LeviLamina or Windows.

## Current implementation

- Native lifecycle registration using the Preloader C++ API.
- LeviLauncher Mod Menu settings for selected shape, hollow mode, preview preference and per-build block limit.
- Persistent typed configuration under the mod's config directory.
- Shared C++20 geometry engine linked into the Android native library.

The menu options and geometry core are real code, but world targeting, preview rendering and block placement are not integrated yet. Selecting a shape does not currently build it in Minecraft.

## Build from GitHub Actions

Open the repository's **Actions** tab, select **Android ARM64 LeviPack**, then choose **Run workflow**. The workflow installs an Android NDK, fetches the Preloader Android SDK, compiles for `arm64-v8a`, packages the files and uploads `LeviBuild-Plus-android-arm64.levipack` as a workflow artifact.

## Compatibility checklist

- [ ] Verify Minecraft 1.26.70 on the intended Android instance.
- [ ] Verify the installed LeviLauncher version and the matching Preloader API.
- [ ] Confirm the package imports and the native module appears in the Mod Menu.
- [ ] Add touch-based point selection and an in-game preview renderer.
- [ ] Connect the shape core to validated Bedrock world placement.
- [ ] Implement Survival inventory accounting and undo/redo.
- [ ] Test world entry/exit, UI focus, repeated use and cleanup on a real ARM64 Android device.

A successful CI build proves the native library compiles and packages. It does not replace real-device testing.
