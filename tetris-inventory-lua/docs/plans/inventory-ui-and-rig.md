# Inventory UI restyle and first plate carrier

## Goal

Replace the rudimentary inventory chrome used to prove nested backpacks with a standalone player screen. Keep the current high-level layout and interactions: equipment on the left, backpack grid in the activity column, rucksack only as recovery, nested packs in the existing floating windows. Give the screen a different theme from both the current khaki tint and the GAMMA SOTA / Squared Away look. Then add one wearable plate carrier with real pockets.

SOTA UI and Squared Away are references only. This mod does not load their scripts, XML, or textures.

## Current path

Opening inventory still goes through Anomaly's Lua `UIInventory`. `modxml_tetris_inventory.script` moves equipment to the left, loot/repair to the center, and the player column to the right. `z_tetris_backpack_inventory.script` draws the equipped backpack grid in the center and hides the stock bag unless loose recovery items remain. Nested packs open as draggable floating panes. The rig is a caption at `equipment > background` with no slot, cell, or contents.

Stock Lua only creates and refreshes equipment cells 1–13. Engine slot 14 is already declared in Anomaly `system.ltx` as the script-animation slot. The next free engine slot is 15, which needs `slot_persistent_15` / `slot_active_15` because `CInventory` stops at the last consecutive pair.

Native contents currently follow `CContainerItem` on backpack-class entities. Lua talks to them through `tetris_backpack_*`. A first rig can reuse that ownership if it is a backpack-class item on slot 15, provided pickup does not auto-equip every `CBackpack` into slot 13.

## Reference notes

- SOTA rearranges stock columns to loot / equipment / player and skins them with faction-tinted sheets. Useful as a polish bar, not as a layout to copy.
- Squared Away 3.4.3 puts equipment left and draws rig pockets plus backpack cells in the player grid. Its rigs are artefact records with Lua pockets, and boxes recreate items on withdraw. We keep native ownership and independent pocket grids.
- GAMMA already ships plate-carrier icons and the stock kevlar world mesh `dynamics\equipments\aa\kevlar`, which also exists in the Dev Anomaly archives.

## Decisions for this increment

- The approved inventory screen is the Tarkov-like mockup: left two thirds of the screen, no top tab bar, one primary weapon slot. Gear sits on the left of that panel. Rig pockets, quick-use, belt, and backpack stack on the right of the same panel. Loot uses the remaining right third.
- Keep stock inventory textures. Empty equipment cells get a picker-background frame so they stay visible after the doll art is hidden.
- Hide the stock rucksack grid in inventory.
- Stock Lua equipment cells are knife, pistol, rifle, grenade, binocular, bolt, outfit, PDA, detector, torch, helmet, and backpack. Artefact slot 11 stays off-screen; artefacts use the five belt cells. The mockup omitted grenade, binocular, bolt, and torch, so the implemented doll adds those four cells.
- Bind the first rig to engine slot 15. Declare that slot in this mod. GAMMA's Wearable Devices also uses slot 15; that conflict is later port work.
- First rig section `tetris_test_carrier` uses the backpack container class so the current engine can own pocket contents. Lua treats that section as a rig, not as the equipped backpack.
- Pocket layout is four groups: two 2×2 magazine pockets, one 3×1 admin pocket, one 2×2 utility pocket. An item must fit wholly inside one pocket.
- Placeholder world model and icon come from the stock kevlar attachment already present in GAMMA and Anomaly.
- Floating nested-pack windows stay as they are.

## Runtime result

In inventory, the player sees a left-justified two-thirds screen. The doll shows binocular, torch, helmet, detector, PDA, armor, one primary, pistol, knife, grenade, bolt, rig, and backpack. The right side of that panel shows rig pockets, four quick-use cells, the five-cell belt, and the backpack grid. Loot opens in the remaining third. Nested backpack floating windows still open from the backpack grid.

## Checks

- DXML still finds the stock equipment, player, npc, and trash widgets in both inventory XML variants.
- Slot 15 appears only when the engine slot exists.
- A spawned carrier can be equipped to the Rig cell, accept a 1×1 item in a pocket, reject a footprint that crosses pockets, and keep contents after unequip if the item stays in a backpack.
- Existing backpack drag, nested open, and box loot still use the same panes.

## Progress

The 15:10 session loaded `ui_inventory_16.xml` and logged the layout patch, then opened inventory twice. The Rig cell XML was present, but the empty slot had no stock doll art, so it did not read as a cell. The console rejected `z_tetris_backpack_inventory.spawn_carrier()` as an unknown command; Lua runs through `run_string`. Night-kit tints and captions are reverted.

The approved mockup is now the live layout target. `modxml_tetris_inventory.script` places the inventory on the left two thirds, moves every visible equipment cell onto the doll, and stacks rig, pockets, belt, and backpack on the right of that panel. `z_tetris_backpack_inventory.script` frames the empty slot cells, hides the rucksack, and draws the container grids in those panels. Loot and repair keep that left panel and put the partner or upgrade column on the remaining third. Trade still uses the two-column partner layout, with the player trade bag filled from backpack contents. In-game confirmation of the new screen is still open.

The live hotfix still auto-equips every contents-capable backpack into slot 13 and refuses pickup without that slot. The isolated worktree `D:\games\dev\.slopray\tetris-rig-engine` now keeps backpack auto-equip on `BACKPACK_SLOT` only and allows a free slot-15 carrier to be picked up. VS2022 DX12 x64 linked `AnomalyDX12.exe` from that tree and the copy at `D:\games\dev\bin\AnomalyDX12-RIG.exe` is the test binary. Lua and LTX are installed in `D:\games\MO2-Dev\mods\tetris-inventory`. In-game pickup, pocket fit, and save/load are still unverified.

Placeholder icon uses the stock backpack rectangle because the kevlar icon is 1×1. World mesh remains `dynamics\equipments\aa\kevlar`.

## Follow-up

Split the rig off the backpack class, audit GAMMA slot 15, and play-test in Dev.