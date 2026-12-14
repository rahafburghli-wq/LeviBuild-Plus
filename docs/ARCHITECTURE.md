# Android architecture

## Current shared core

`core/` is a standard C++20 library. It converts a shape request into a deterministic, de-duplicated list of block coordinates. It has no Minecraft headers or platform dependencies.

Safety properties:
- configurable per-action block cap, with a hard maximum of 1,000,000;
- bounded scan work to stop pathological geometry requests;
- empty result if any safety limit is hit;
- deterministic coordinate ordering.

## Integration layers still required

```text
Android touch menu
       |
LeviLauncher input / lifecycle adapter
       |
Selection + shape request + modifiers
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

## LeviLauncher integration

The Android adapter must use the exact lifecycle, UI and world APIs exported by the target LeviLauncher/LeviPack loader version. Do not copy guessed function signatures from another release. Before adding hooks, record and verify:
- exact Minecraft 1.26.70 Android build and ABI;
- exact LeviLauncher version and loader API;
- supported ARM64 native toolchain and packaging layout;
- available APIs for input, world reads/writes, rendering and inventory.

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

The shared core is not itself a LeviPack. A working release also needs the correct Android LeviLauncher entry point, metadata, native library integration, UI hooks and package structure. Only produce an installable ARM64 `.levipack` after that integration is implemented and tested on a device.
