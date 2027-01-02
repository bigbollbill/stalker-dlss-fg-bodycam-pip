# Pickup routing, rig drop, and enemy loot

## Outcome

World pickup and corpse loot put rigs, bags, armor, helmets, and weapons into an empty dedicated slot first, then into the backpack. Other items go into worn storage: rig pockets, then the backpack, then the artefact belt. Dropping a worn rig keeps the same parented contents as dropping a backpack. Corpse loot shows the enemy doll, worn containers, and remaining ruck.

## Observed flow

World pickup currently accepts an item when a backpack is equipped, or when the item is a backpack or rig and that slot is empty. If the backpack cannot fit the item, the engine equips only when `TetrisPickupSlot` finds a free compatible slot. Loose items then route only into the equipped backpack.

`CInventory::DropItem` drops the container object itself. Loaded backpack-class items, including the rig, keep children parented. Lua `Action_Drop` uses `db.actor:drop_item`.

Stock corpse loot fills `npc_bag` from `ParseInventory(npc, all)`. There is no NPC equipment doll. Native `tetris_pack_accessible` currently walks only to the actor, so items inside an NPC backpack cannot move through `tetris_backpack_move`.

## Decision

Joseph specified the four behaviors. Slot-first gear is knife, pistol, rifle, grenade, outfit, helmet, backpack, and rig. Other items use rig, backpack, then belt. Enemy loot applies to dead non-companion NPCs. Character-rigging stays untouched.

## Increments

1. Engine pickup: empty dedicated slot, otherwise container space. Lua routes the same way.
2. Confirm rig drop keeps children; log the child count on drop.
3. Corpse loot doll and container panes; allow nearby NPC-owned containers.
4. Install Dev, rebuild RIG if engine changed, update draft PR 1, do not merge.

## Progress

Implemented on `tetris-inventory`. World pickup equips slot-first gear when a dedicated slot is empty, otherwise Lua stores gear in the backpack and other items in the rig, backpack, or artefact belt. `CInventory::DropItem` still drops the container object and leaves children parented; Lua now logs the child count. Corpse loot shows an NPC doll, worn backpack and rig panes, and remaining ruck. Nearby NPC-owned containers are accessible to `tetris_backpack_move`. In-game checks remain.
