# Rig inventory interactions

## Question

The plate carrier can be equipped and its pockets accept items. What still prevents a production inventory pass for that rig: context menu, icon, and drag and drop?

## Observed flow

Opening inventory still goes through Anomaly `UIInventory`. This mod wraps that class in `z_tetris_backpack_inventory.script` and patches the XML in `modxml_tetris_inventory.script`. The live Dev log from 15:55 shows the layout patch, `Rig slot cell created`, and `Spawned tetris_test_carrier`. The installed MO2 scripts match both the Lua repo and the fork worktree.

The carrier is `[tetris_test_carrier]:itm_backpack` with `slot = 14`, so the engine slot is 15. Lua treats that section as a rig, not as the equipped backpack. Native contents still come from the backpack container class.

```mermaid
flowchart TD
    spawn["run_string spawn_carrier"] --> ruck["Actor rucksack"]
    ruck --> packGrid["Backpack grid via loose-item routing"]
    packGrid --> slot["Rig cell 15"]
    slot --> pockets["Four pocket panes"]
    packGrid --> rightClick["Right click"]
    slot --> rightClick
    packGrid --> drag["Drag"]
    slot --> drag
```

### Context menu

Stock right-click calls `UIInventory:On_CC_Mouse2`, then `InitProperties`. Equip is allowed only when the bag is `actor_bag` and `SCANNED_SLOTS[slot]` is true. Slot 15 is absent from `SCANNED_SLOTS`. Unequip is a stock property of `actor_equ` and does not use that scan.

This mod replaces `On_CC_Mouse2` for storage screens. The custom menu runs when the click is in a Tetris pane, or when the item is a backpack. A rig in the backpack grid takes the custom path. That path offers Equip only through `Cond_Equip(item, "actor_bag")`, which fails because the bag is `tetris_pack`. The remaining action is Drop. A rig on the Rig cell falls through to the stock menu, which can offer Unequip and Drop.

Source: stock `ui_inventory.script` `InitProperties`, `Cond_Equip`, and `properties.to_slot` / `to_ruck`; `_g.script` `SCANNED_SLOTS`; `z_tetris_backpack_inventory.script` `On_CC_Mouse2`.

### Drag

Stock drag equips from `actor_bag` onto a matching `slot_cell`. This mod hides the rucksack, so gear moves through the backpack grid instead. Dragging from a Tetris pane onto `actor_equ` calls `tetris_backpack_equip`. That native call accepts slot 15 when the item's base slot is 15 and the slot is free.

Dragging the equipped rig back onto the backpack grid is a different path. `can_drop` rejects a container unless the target pane has nesting. `TetrisBackpackNesting()` currently returns true, so a backpack pane can accept the rig as a nested container. Rig pockets set `tetris_nesting = false`, so a rig cannot be dropped into its own pockets. Whether the live drag from the Rig cell actually starts and lands is still a runtime check.

Source: `On_CC_DragDrop`, `can_drop`, `equip`, `TetrisBackpackEquip`, `TetrisBackpackNesting`.

### Icon

`tetris_test_carrier` inherits `itm_backpack` and sets `inv_grid_x = 76`, `inv_grid_y = 0`, size 2×2. That is the stock backpack rectangle on `ui\ui_icon_equipment`. The earlier plan already recorded that the kevlar attachment icon is 1×1 at `inv_grid_x = 5`, `inv_grid_y = 19`, which is why the backpack rectangle was used as a placeholder. The mod currently ships no icon texture of its own.

## Constraints

- Keep native container ownership. Do not recreate pocket contents on unequip.
- Keep SOTA and Squared Away as references only. Do not load their scripts or icon sheets.
- Slot 15 still needs this mod's `slot_cell[15]` mapping. Stock Lua never scans that slot.
- The hidden rucksack means Equip, Unequip, and drag cannot rely on `actor_bag` as the visible player bag.

## What a runtime check would settle

- Right-click the unequipped rig in the backpack grid: which actions appear.
- Right-click the equipped Rig cell: whether Unequip and Drop appear and succeed.
- Drag the rig from the backpack grid onto the Rig cell, and from the Rig cell back onto the backpack grid, including with items in its pockets.
- Whether the current 2×2 backpack icon is what the player sees in the grid and in the Rig cell.

## Design points

- Unequipped rigs should occupy backpack cells as carried gear and keep their pocket contents. Opening those pockets while the rig is unequipped is a separate choice.
- The context menu should offer Equip, Unequip, and Drop from the visible panes, without depending on `actor_bag` or `SCANNED_SLOTS`.
- The icon should be a mod-owned plate-carrier image at the current 2×2 footprint, unless a different size is chosen.
