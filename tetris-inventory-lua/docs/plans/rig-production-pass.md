# Rig production pass

## Goal

Make the plate carrier behave like worn gear on the inventory screen. The player can right-click it, see a carrier icon instead of the backpack rectangle, and drag it between the backpack grid and the Rig cell. Pocket contents stay inside the carrier.

This continues [inventory-ui-and-rig.md](inventory-ui-and-rig.md). The source trace is in [rig-inventory-interactions.md](rig-inventory-interactions.md).

## Current path

The carrier can be spawned, equipped, and filled. The visible inventory bag is the backpack grid. Stock Equip still requires `actor_bag` and `SCANNED_SLOTS`, and slot 15 is in neither. A right-click on the unequipped rig therefore reaches the custom menu and cannot offer Equip. The item still uses the inherited backpack icon.

```mermaid
flowchart LR
    grid["Backpack grid"] -->|"double click or drag to Rig cell"| slot["Rig cell 15"]
    slot -->|"stock Unequip, if the menu appears"| grid
    grid -->|"right click"| dropOnly["Drop only"]
    slot --> pockets["Pocket panes"]
```

## Proposed path

Treat the rig as equipment that happens to own pockets.

- Right-click on the backpack grid, a loot box, or the Rig cell builds a Tetris menu. Equip uses the rig's base slot and `tetris_backpack_equip`. Unequip moves the rig into a free backpack rectangle and keeps its contents. Drop uses the existing container drop path.
- Drag from the backpack grid onto the Rig cell equips it. Drag from the Rig cell onto a free backpack rectangle unequips it. Pockets reject the rig itself. A filled rig keeps its pocket items.
- `tetris_test_carrier` points at a mod-owned 2×3 icon sheet.

Stock `Cond_Equip` stays unchanged for ordinary `actor_bag` items. This pass adds a Tetris equip check for the hidden-rucksack screen.

## Decisions

**Unequipped pockets.** Recommendation: keep contents, show pockets only while the rig is worn. That matches the current screen and avoids a second floating rig window. The alternative is an Open action like nested backpacks. That is useful later, and it is not required for Equip, Unequip, or drag.

**Icon.** Approved: 2×3. The placeholder is the Crye JPC 2.0 gear icon extracted from the local OPERATOR build, fitted to a 100×150 sheet at `ui\ui_tetris_rig`.

**Container API.** Approved: Lua talks to carryable containers through the native `CContainerItem` bindings. The live engine still exports those bindings as `tetris_backpack_*`. Boxes keep `tetris_box_item_count` and `iterate_inventory_box`.

**Approvals.** The developer approved the production pass, the container API constraint, and the 2×3 icon. Unequipped pockets stay hidden. The Tetris menu owns rig actions.

**Context menu ownership.** Recommendation: handle the rig in the existing Tetris menu, including the Rig cell. Falling back to the stock menu leaves Equip blocked by `actor_bag` and `SCANNED_SLOTS`.

## Increments

1. Context menu. Right-click the unequipped rig and see Equip and Drop. Right-click the worn rig and see Unequip and Drop. Equip fills the Rig cell. Unequip returns the rig to the backpack with its pocket items.
2. Drag. Drag the rig from the backpack grid to the Rig cell, and back. Dropping it on a pocket or on itself does nothing useful and does not lose contents.
3. Icon. The backpack grid and the Rig cell show the new carrier icon at 2×3.

Each increment is installed to `D:\games\MO2-Dev\mods\tetris-inventory` and checked in Dev. A failed native transfer returns to the engine ownership path before more Lua work.

## Progress

Lua now wraps the native container bindings, offers Equip / Unequip / Drop for the rig, and accepts drag between the backpack grid and the Rig cell. The carrier uses the OPERATOR JPC placeholder at 2×3. Files are installed in `D:\games\MO2-Dev\mods\tetris-inventory`.

The 16:24 Dev session showed the worn rig and its pockets, and it also showed two remaining faults. Stock `UICellContainer:Update` walks `1 .. #self.cell`. Slot 15 sits after a hole at 14, so the Rig cell never becomes `hover.idx`. Right-click and drag from the worn rig never start. The same session also showed blank status icons: stock Lua never textures `icon:normal`, and those glyphs lived on `ui_inGame2_inventory_back`, which this layout hides.

The hover patch now creates a hidden dummy cell 14 so stock iteration can reach slot 15, and it still hovers slot 15 explicitly with the same manual-cell test stock uses. Status icons restore `ui_inGame2_inv_state_<name>` onto `icon:normal`. Because the rucksack stays hidden, loot, repair, and trade now use the backpack grid and the native container move path, including corpse and trader owners. In-game confirmation is still open.

The live item is still `[tetris_test_carrier]:itm_backpack`, so the engine instantiates `CBackpack`, which is a `CContainerItem`. Pocket grouping remains Lua. A dedicated rig class is still later work.

## Out of scope

Trade layout, GAMMA slot 15, splitting the rig off the backpack class, and opening an unequipped rig.
