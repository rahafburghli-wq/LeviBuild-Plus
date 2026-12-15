# Feature specification

This is an original Bedrock implementation plan inspired by multi-block building workflows. It does not copy Java mod code.

## MVP: shape placement

The player selects a tool, marks the anchor and dimensions, previews the result, then confirms or cancels.

| Tool | Shape | Options |
| --- | --- | --- |
| Line | 3D line between two points | Straight |
| Wall | Vertical rectangular plane | Filled / hollow |
| Floor | Horizontal X/Z rectangle | Filled / hollow |
| Cube | Axis-aligned cuboid | Filled / hollow |
| Circle | Horizontal disk | Filled / outline |
| Cylinder | Vertical cylinder | Filled / hollow |
| Sphere | Sphere around its anchor | Filled / shell |

The shared geometry engine returns block positions only. It never accesses Minecraft memory, changes a world, bypasses permissions or consumes items.

## Additional tools

- **Mirror:** reflect a placement across a selected plane.
- **Array:** repeat a placement by an integer offset and count.
- **Randomizer:** choose blocks from a user-defined palette.
- **Replace filters:** air only, blocks and air, blocks only, or match offhand.
- **Undo/redo:** track prior and new states for LeviBuild+ operations only.

## Placement rules

- The first Android preview milestone is a non-destructive wireframe: press A while aiming at a block, press B while aiming at the second block, and press Clear to remove it. The preview is generated from the selected shape and does not change the world.
- A full shaded block hologram and a separate placement confirmation flow remain future work.
- Display total block count and material requirements before confirmation.
- Creative and Survival use separate policies.
- Survival mode must reserve and consume real matching inventory stacks; it must never create free blocks.
- Protect block entities and containers from replacement by default.
- Put a configurable hard cap on blocks per action and per tick.
- Reject oversized builds clearly; do not silently truncate them.
- Revalidate the world and inventory at confirmation time.

## Android interaction

- Touch-first controls with large buttons; no keyboard required.
- Simple flow: Select tool → Set first point → Set dimensions → Preview → Confirm / Cancel.
- Show a block count and material summary before placement.
- Menus must not close when the player taps inside a control panel.
- Controls must close cleanly when leaving a world or opening unrelated screens.

## Undo / redo safety

Only changes created by LeviBuild+ are eligible. Store each position's previous and new state. Before undoing, verify the current state still matches the recorded new state; otherwise skip safely to avoid overwriting later player or server changes. Bound the journal size.

## Later features

- Angled line and wall.
- Slope floor.
- Radial array.
- Copy/paste saved templates.
- Block interaction helpers after vanilla interaction semantics are understood.
