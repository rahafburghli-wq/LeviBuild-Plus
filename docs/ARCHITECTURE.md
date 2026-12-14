# Android architecture

## Current shared core

`core/` is a standard C++20 library. It converts a shape request into a deterministic, de-duplicated list of block coordinates. It has no Minecraft headers or platform dependencies.

Safety properties:
- configurable per-action block cap, with a hard maximum of 1,000,000;
- bounded scan work to stop pathological geometry requests;
- empty result if any safety limit is hit;
- deterministic coordinate ordering.

## Current Android lifecycle shell

`platform/android/src/LeviBuildMod.cpp` uses the official Preloader Android lifecycle registration and Mod Menu APIs. It registers a settings module and persists the chosen shape, hollow mode, preview preference and block cap. The configuration is not yet connected to game targeting or world mutation.

## Planned integration layers

```text
Android Mod Menu + touch controls
       |
Preloader lifecycle / input adapter
       |
Two-point world selection
       |
Shape request + modifiers
       |
C++ geometry core
       |
In-game preview renderer
       |
Placement validator
       |
Bedrock world adapter
       |
Inventory transaction + undo journal
```

## Required game integration

Before adding world hooks, verify the exact Android Minecraft 1.26.70 build and the supported APIs in the matching Preloader SDK. Do not copy guessed function signatures or offsets from another release. Record which runtime APIs support input, world reads/writes, rendering and inventory.

## Placement transaction

1. Generate positions.
2. Apply modifiers and de-duplicate.
3. Validate world bounds, action cap, replace policy and protection rules.
4. Calculate required inventory.
5. Present preview and ask for confirmation.
6. Revalidate at commit time.
7. Apply a bounded placement transaction.
8. Save before/after states to the undo journal.

If validation or placement fails, do not report success. Restore partial changes when the platform API supports safe rollback.

## Packaging boundary

The GitHub Actions workflow builds an ARM64 native library and packages it with the Preloader manifest and config files as a `.levipack`. Compilation and packaging do not prove that the unfinished shape tools work in-game. The package must be imported and tested on a real Android device before any functional release claim.
