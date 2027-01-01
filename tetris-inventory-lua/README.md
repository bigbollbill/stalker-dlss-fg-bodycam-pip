# Tetris Inventory Lua Mod

The current prototype adds a 6×5 grid to the `grid_test_box` loot pane in Anomaly's Lua inventory. It supports drag placement, separate items, and layout recovery when the box reopens.

## Dev installation

Install this repository's `gamedata` directory as a MO2 mod. Use the Dev profile and enable only one grid crate POC mod. Launch through MO2 and spawn a fresh `grid_test_box` from the debug Object Spawner. The game log marks the Lua hooks with `[Lua grid]`.

The Slop-Ray engine fork is a sibling checkout in the Tetris Inventory workspace. The nested backpack design is in the engine fork's `docs/planning` folder.
