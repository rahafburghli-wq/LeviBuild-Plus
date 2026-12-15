# Android ARM64 / LeviLauncher

**Only target in this repository:** Android ARM64 native mod, packaged as a LeviPack and loaded through LeviLauncher's Preloader Android SDK. This project does not target LeviLamina or Windows.

## Current implementation

- Native lifecycle registration using the Preloader C++ API.
- A custom touch-interactive radial shape wheel and dark/green Builder panel, with seven selectable shape sectors, Filled/Hollow buttons, anchor status, dismiss behavior and an advanced-settings shortcut.
- LeviLauncher Mod Menu V2 categories for Builder, Preview & Safety, and Quick Guide.
- Styled floating Build, A, B and Clear touch shortcuts.
- Persistent typed configuration under the mod's config directory.
- Shared C++20 geometry engine linked into the Android native library.
- Runtime-resolved world-render preview hook with A, B and Clear touch buttons.

The radial wheel uses Preloader touch callbacks and custom HUD draw commands. Open it with the floating Build shortcut, tap a wedge to choose a shape, switch Filled/Hollow in the right panel, then aim at a block and press A followed by B. The panel can also open the advanced Mod Menu settings. Tap the close icon or outside the panel to dismiss it. Use Clear to remove the preview. This UI and the world preview have not yet been verified on a real device or confirmed against every 1.26.70 build. It does not place blocks.

## Build from GitHub Actions

Open the repository's **Actions** tab, select **Android ARM64 LeviPack**, then choose **Run workflow**. The workflow installs an Android NDK, fetches the Preloader Android SDK, compiles for `arm64-v8a`, packages the files and uploads `LeviBuild-Plus-android-arm64.levipack` as a workflow artifact.

## Compatibility checklist

- [ ] Verify Minecraft 1.26.70 on the intended Android instance.
- [ ] Verify the installed LeviLauncher version and the matching Preloader API.
- [ ] Confirm the package imports and the native module appears in the Mod Menu.
- [x] Add a touch-driven radial shape selector and in-game Builder panel.
- [x] Add touch-based anchor shortcuts and a preview renderer (device testing still required).
- [ ] Connect the shape core to validated Bedrock world placement.
- [ ] Implement Survival inventory accounting and undo/redo.
- [ ] Test world entry/exit, UI focus, repeated use and cleanup on a real ARM64 Android device.

A successful CI build proves the native library compiles and packages. It does not replace real-device testing.
