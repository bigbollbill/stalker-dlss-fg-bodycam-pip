# Nested backpack POC work tracker

[Container expansion design](container-expansion.md) covers existing and new carryable containers, static boxes, and the first rig.

The first playable target uses the stock Anomaly `itm_backpack` section. Multiple instances of that one section can nest inside one another. The stock item keeps its model, 2×2 carried footprint, equipment slot, and bonuses. For the first layout, use one fixed 6×5 grid in the Lua mod. Give the layout a section lookup so other item sections can later supply their own sizes and pocket groups through mod configuration. [Detailed design](nested-backpack-implementation.md)

Both checkouts use `feat/nested-backpack-poc`. The default engine lint run uses changed-line cpplint and Ruff. Lizard runs on request with `--complexity`.

## 0. Temporary debug logging

- [ ] Add Dev-only traces for native moves, Lua reservations and outcomes, A-Life capture and replay, and save/load reconciliation. Correlate events by request ID where applicable and include item and owner IDs, counts, and failure reasons. Log transitions and anomalies only.
- [ ] Use the traces to verify ownership, rollback, and streaming checkpoints. Remove the temporary traces and flag after the POC passes verification.
* Add logging as you work through features.

## 1. Player inventory presentation

The UI keeps the vanilla two-thirds footprint and the stock slot actions. The [storage-pane design](player-inventory-replacement.md) replaces only the rucksack region within the I screen.

- [x] Audit stock slot indices and equipment hooks. Use Lua equipment slots 3 and 2 for the primary and secondary presentation, 12 for helmet, 13 for backpack, and 8 for PDA. Retain the actual stock weapon compatibility checks. Artifacts use the existing outfit-dependent belt. Device shows the stock detector slot 9. Retain torch and the remaining existing equipment controls. Rig is a visual placeholder in this POC.
- [x] Build an interactive preview with two layouts. Field kit uses a compact equipment column next to storage. Inventory workspace keeps equipment across the top and prioritizes room for open containers. Both demonstrate the equipped pane and click-to-open nested views using fixture data. [Open the drafts](../../tetris-inventory-lua/docs/plans/player-inventory-preview.html)
- [x] Replace the stock widget layout when DXML reads Anomaly's inventory XML. The equipment column is left, partner loot/repair is centered, and carried items stay on the right until native backpack storage can take over. Use flat panel art and a reserved rig position. [DXML patch](../../tetris-inventory-lua/gamedata/scripts/modxml_tetris_inventory.script)
- [x] Tested the patch with the extracted DXML parser and both stock inventory XML variants. Verified that the drop target is separate from equipment and the stock slot, bag, and trade nodes remain available.
- [ ] Verify the new layout in Dev after a full restart. Check the Replaced inventory widgets log line and visually verify both inventory and loot/trade. Check drag-to-drop, equipment and belt restrictions, and the repair pane in its new column.

- [ ] Constrain the inventory UI to the right two-thirds of the screen. Keep equipment and backpack panes within that footprint and test standard and widescreen aspect ratios. Restyle the panels and slot borders to match STALKER's field equipment, using muted colors, sparse texture, and stock item art.

## 2. Stock backpack as a native container

### Equipped stock backpack inventory pass

- [x] Extract native live ownership into `CContainerItem`, with `CBackpack` opting in for `itm_backpack`. Expose direct live children to Lua and accept ordinary non-quest rucksack items through the verified native transfer.
- [x] Add a visible 6×5 pane in the stock inventory. Drag a loose item onto the cell that should become its top-left corner or double-click it for first-fit placement. Double-click a packed item to return it to the loose-items pane. No automatic grouping in the backpack.
- [x] Migrate once per save when the stock pack is equipped and its native contents are available. Leave rejected and oversized items visible in the rucksack. The stock pane is hidden in player inventory only while the equipped test pack is active and the rucksack is empty.
- [x] Build DX12, test both stock XML variants with the DXML parser, and exercise the Lua hooks with fixtures for migration, rejected and successful drops, anchors across panel resets, and retrieval.
- [x] Install the DX12 build and both Lua scripts in MO2 Dev.
- [x] Compile and install the corrected DX12 executable from Slop-Ray v0.8.1-hotfix (7087fb6a, upstream dev and release tag), with the native inventory patch in the local feat/nested-backpack-v081-hotfix worktree at D:/games/dev/.slopray/tetris-081-source. Verify both the ray-tracing capability string and backpack binding in the installed binary. The first build used upstream main (7c419684) and identified as v0.7.9-dev. Check the ray-tracing menu and active preset during the next Dev play-test.
- [ ] Play-test in MO2 Dev with a disposable save. Check the equipped pane, migration counts, drag overlap and bounds rejection, item IDs and weight, and stock behavior with the backpack slot empty. Save/reload and level transitions with contents remain separate verification checkpoints.
- [ ] Replace the interim Lua anchors with save-safe layout identity after native lifecycle verification. Route stock pickup, loot, purchases, grants, and unequip before removing the rucksack recovery pane permanently.

### Equipped stock backpack smoke test

- [x] Add the single-player Dev transfer for one ordinary medkit and the exact equipped itm_backpack. Transfer the same item between the actor rucksack and pack, verify both ownership projections, and log the item ID on each transfer. Keep the loaded-pack move and legacy stash paths guarded during this test.
- [x] Verify the console command wrapper with Lua fixture tests for store, retrieve, rejection, and stash guards.
- [x] Built and installed the DX12 test binary and Lua file in MO2 Dev. The existing DX12 + Frame Gen entry runs with -dbg.
- [ ] Runtime check with a disposable save. Equip itm_backpack and put a stock medkit in the rucksack. Use run_string z_tetris_equipped_test.store_medkit() and run_string z_tetris_equipped_test.retrieve_medkit(). Confirm the same item ID moves both ways and the pack count goes 0 to 1 to 0. Check carried weight and rejection when the pack is full or empty. Empty the pack before saving or changing levels until lifecycle verification is complete.


- [x] Add a first read-only native binding for the exact stock `itm_backpack`. Report its direct server child count to Lua and return unavailable for other items or missing server entities. Add a Dev log at player inventory open to confirm the equipped pack and native binding. Transfers and live containment still need their own implementation.

- [x] Implement the proposed shared `CContainerItem` contents behavior under the existing `CBackpack` path. Opt in the exact server section `itm_backpack`. Its derived LTX sections also inherit `EQ_BAKPK`, so an engine class ID alone would enable more items than requested. Keep standard item behavior and the existing identifying section for the selected pack.
- [ ] Add direct live child IDs and take/release handlers. Establish parent pointers and visibility through the existing primitives. Clear stale membership on release, reference loss and destruction. Verify spawn-generated takes, deferred spawns, and repeated events.
- [ ] Suppress the old Deploy as Stash menu action and guard its callable entry for `itm_backpack` when the POC is active. The legacy path releases the wearable pack and spawns `inv_backpack`. Keep it out of the loaded pack's lifecycle and leave other sections' action in place. Verify standard world drop and pickup of the same loaded instance.
- [ ] Add a native move contract with desired item, expected source, and destination. Validate ownership, access, admission, source placement, cycle safety, and configured depth before source release. Update server edges, A-Life membership, and both live endpoints. Publish completion once they agree. Audit stock `transfer_item` calls touching the test pack so their existing release/take pair cannot bypass the move boundary.
- [ ] Make loaded weight include descendants once. Invalidate actor weight on both ancestor chains. Verify movement between two carried packs leaves weight unchanged and ground pickup adds the full loaded weight once.
- [ ] Record parent-first child edges in `CALifeSwitchManager::remove_online` before recursive teardown. Apply branch retention rules before replay. Restore retained server objects and immediate parent links once. Reuse the crate's per-child bookkeeping, including when a stock crate is the root. Spawn parents before children in `add_online` and use spawn-generated take events for the live projection.
- [ ] Debug-test actor → A → B, B-to-A moves, cycle and depth rejections, a forced failed transfer, loaded pickup/drop, and A-Life transitions. Test world pack roots and ordinary crates with a loaded pack and an ordinary child. Verify nested native save/load and level transitions before choosing the Lua placement identity strategy.

- [ ] Preserve the player's direct equipment slots and belt membership. Route loose pickup, loot, purchase, grants, and unequip to the equipped backpack, and gate native actor ruck admission in POC mode. Keep the stock ruck implementation for NPCs and compatibility. Audit quick-use lookup and forced unequip on outfit change.
- [ ] Test an empty backpack slot, full backpack, rejected equipment swap, and legacy save with loose actor items. Pick up the first eligible backpack directly to its slot. Refuse loose pickup or unequip when there is no destination or no fit. Provide a visible migration/recovery route for pre-existing items before hiding the stock player bag.

## 3. Container inventory UI

- [ ] Feed the shared Lua grid one fixed descriptor keyed by `itm_backpack`. Give group IDs and saved anchors the same shape that future per-item layouts and rig pockets will use.
- [ ] Clicking a container in an inventory opens its contents beside the source pane. Its item selection can still coexist with the existing context menu and drag action. Close stale panes when the root is moved out of reach, destroyed, or replaced on load.
- [ ] Keep the equipped pack's grid visible beside the normal actor inventory. Read the stock equipped item and refresh when the slot changes. Support transfers between equipment slots or the belt and the pack, and between a visible inner and outer pack. Remove the stock rucksack pane as normal player storage once its incoming paths are rerouted. Reposition within one pack in Lua.
- [ ] Reserve the drop rectangle before sending the native request. Commit only after native success. On rejection, clear the reservation and keep the source layout. Confirm no auto-grouping, retrieval from overflow, and coherent results on close/reopen.

### Grid interaction and streaming diagnostics

- [x] Keep the equipped backpack panel, grid lines, preview, and hit test on the same cell geometry. Preserve stock Anomaly panel textures with a muted tint.
- [x] Move existing items within the backpack, ignoring their own footprint for overlap checks. Show a green or red footprint for incoming and internal drags. Allow dragging back into the rucksack and keep stock double-click behavior.
- [x] Verify both stock XML variants and Lua fixtures for preview colors, overlap rejection, internal moves, release over the source icon, and retrieval. Deploy the Lua changes in MO2 Dev.
- [ ] Confirm grid alignment and preview visibility in game at both aspect ratios. Test a multi-cell item moved one cell with the original and destination footprints overlapping.
- [x] Build and install the hotfix branch with read-only A-Life ownership tracing before teardown and after online spawn. Verify the installed binary includes the trace, ray-tracing capability, and backpack binding.
- [ ] Compare native pre-unload and post-online parent/child logs in a disposable save. Decide retention and restore rules when a parent is absent, then replay only retained edges and verify the same contained entities are restored. The current diagnostic reads ownership without changing A-Life behavior. Keep nested transfers gated until that lifecycle is verified.

### Loaded backpack streaming source pass

- [x] Save per-pack Lua anchors against the pack and item ID/name. Reconcile dimensions and current engine membership on load. Place icon and shadow at their cell origin and use the stock cell stride for the grid. Lua fixtures passed, and the Lua files are installed in Dev.
- [x] Stage unbuilt native changes on feat/nested-backpack-v081-hotfix. Allow stock actor ground drop of a loaded pack. Let the equipped pack receive another stock pack through a deliberate drag. Keep the stock pickup path and validate the server subtree before moving a pack.
- [x] Stage unbuilt parent-first A-Life capture and replay. Leave direct actor and crate restoration to stock handlers. Replay edges under backpacks, and restore a saveable child as a world object at the root location when its parent was discarded. Online spawn starts at the correct root and recursively spawns backpack children.
- [x] Leave nesting depth uncapped. Validate every moved descendant against its live and server parent, and reject cycles or duplicate ownership. Bring restored backpack descendants online using an iterative parent-first walk.
- [x] Route new loose items to the equipped backpack on the next actor update, after stock loot or trade finishes. Keep the stock rucksack as a compatibility and recovery path for no pack, insufficient space, rejected items and deliberate retrieval. Confirmed deferred routing and recovery with Lua fixtures.
- [x] Build and install the hotfix with native nesting and A-Life restore. The extracted C++ validator fixture accepted a twelve-container chain and rejected a destination inside that subtree, missing live membership, duplicate links, and a cycle.
- [ ] In a disposable save, assemble a chain more than five containers deep with a common item in the innermost pack. Drop the outer pack and leave until the log shows before-offline. Return and check after-online, pick up and equip the outer pack, then retrieve and equip each inner pack. Check that the innermost item and coordinates survive. Check ordinary world crates and no-pack/full-pack recovery.

### Backpack-only player storage

- [x] Reject ordinary pickup and loot when the backpack slot has no test pack. Allow pickup of the stock test backpack into an eligible empty slot and equip it. Block purchases before stock trade debits money when the player has no backpack.
- [x] Remove pack-to-rucksack transfers from native and Lua. Send manual unequip requests directly to the backpack when an item fits. Use the existing Drop target to put an item from the pack on the ground.
- [x] Treat the actor rucksack as stock staging and recovery. Retry loose items on equipping a pack, acquiring items, or freeing or rearranging cells. Preserve items that cannot be stowed, including legacy items and items transferred through stock or scripted paths.
- [ ] Verify in game with a disposable save. Without a pack, try taking an ordinary item from the ground and from a crate. Confirm the item stays at its source. Pick up the stock backpack and confirm it equips. Confirm ordinary pickups go into its grid. Try dragging a packed item back to the loose-item pane, then onto the Drop target.

### Nested panes, equipment and pickup admission

- [x] Restore the stock center anchor for backpack icons and use the same cell geometry for icons, grid, and preview.
- [x] Reuse the stock item-properties popup for Open, Equip and Drop. Allow dropping the equipped backpack from its slot. Route packed items into compatible free slots or the artifact belt through a native ownership transfer.
- [x] Open a carried backpack in a second pane. Drop an item on another backpack icon for automatic placement, or use the open pane for exact placement. Validate ownership before moving between carried containers.
- [x] Check backpack fit before world pickup, loot and purchases. Drop manual migration and deferred routing overflow at the player. Preserve quest items that cannot be moved.
- [ ] Verify the visual alignment and these interactions in MO2 Dev. Exercise occupied and incompatible slots, dropping an equipped loaded backpack, and loading a save with overflow. Then do the loaded-pack A-Life unload/return test.

### Drop position

- [x] Start the physics shell for items dropped from carried backpacks at the actor's current pose. The old position assignment was overwritten when shell activation copied the backpack's cached world transform. Keep the stock short pickup delay.
- [ ] Equip a backpack at A, walk to B, and drop an item from the equipped pack and then from a nested pack. Both should appear near B.

### Pickup fallback and floating nested pane

- [x] Offer a free compatible equipment slot when the equipped backpack has no fit. Revalidate the slot before accepting the take on the live actor. Reuse configured base slots and the two primary weapon positions. Keep the empty-backpack-slot rule from the previous pass.
- [x] Give the nested pane a draggable header. Clamp it to the inventory window and let the dragged item continue to use the pane's actual position for hit testing.
- [x] Fix the observed drag-release crash at the floating pane. Compare pane IDs rather than luabind window instances. A targeted regression reproduces the previous equality error and passes with the fix.
- [x] Keep one floating pane per open carried backpack. Give panes independent drag handles and close buttons. Route pointer events to the top pane and remember each position while the inventory is open. Close stale views when the item is no longer carried. Lua fixtures cover overlapping panes, closing one, and transferring between two floating panes.
- [ ] In game, try a pickup with a full pack and the compatible slot open, then repeat with that slot occupied. Move the nested pane across the equipped grid and drag an item between the grids at the new positions. Retest item drops after walking away from the backpack's pickup location.

### Packed-item actions and world-backpack persistence

- [x] Use stock predicates for item actions in the backpack popup. Expose Use for medicines and food, Equip for equippable items, and stock weapon actions when applicable. Invoke the stock consume hook and inventory effects, then restore an item with remaining uses to its original backpack.
- [x] Synchronize a dropped online backpack's live position into its server entity after drop, before save serialization, and before A-Life unload. Resolve its level node from that position and update the game-graph vertex. Log the position, node, graph, and child count.
- [ ] In Dev, use a consumable from a nested pane and verify remaining uses. Drop a loaded backpack in a recognizable location and save/reload. Then exit and return to the level, and separately move far enough to trigger a confirmed A-Life before-offline/after-online pair.

### Ground containers have two actions

- [ ] Preserve stock Use / pickup for a dropped pack. Dev currently binds Use to F. It should pick up the same pack and its retained subtree through the actor's normal admission path. Preserve the action for ordinary items and the existing loot behavior for world crates. [Use action](../../src/xrGame/ActorInput.cpp#L538) · [Pickup dispatch](../../src/xrGame/Actor_Feel.cpp#L266)
- [ ] Add a separate rebindable Inspect Container input when the native container capability is available. Resolve the crosshair target and require an online, reachable, unparented container with contents support. Open the existing Lua grid against its handle as a world container and leave the pack on the ground. Consume the binding only when inspection opens. The stock pre-key hook can intercept input and the engine exports crosshair target and distance queries. Verify that the chosen binding plays well with MO2 and does not shadow an existing action. [Input interception](../../src/xrGame/Level_input.cpp#L198) · [Target query](../../src/xrGame/level_script.cpp#L2620)
- [ ] Revalidate the ground root on every native transfer. Close the pane if the pack is picked up, goes offline, is destroyed, or becomes inaccessible. A move with a stale source or destination must reject without releasing the item. Check empty and loaded packs, out-of-range inspect, close then pickup, and the existing Use behavior on an ordinary crate.

## 4. Engine and integration checks

- [ ] Review normal actor take/drop and equip/unequip, the child ownership event path, spawn deferral, attachment hooks, Lua inventory notifications, legacy deploy, and forced delete/consume/disassemble routes. Explicitly decline exposed destructive actions on loaded test packs when the POC has no move policy for their contents. Keep A-Life unload separate from permanent deletion.
- [ ] Check moving a stashed or equipped pack through native, menu, and scripted paths. Confirm stock backpacks, equipment restrictions, NPC inventories, and world boxes through their normal entry points.
- [ ] Record the Dev MO2 profile, engine build, test save and observations. Close each checkpoint against runtime evidence.

## Source trail for the next increment

- `UIInventory:UpdateSlots`, `UpdateBelt` and `On_CC_DragDrop` are in the unpacked Anomaly `ui_inventory.script`. The live entry-point trace is in the [crate walkthrough](../grid_inventory_walkthrough.md).
- Base pack config is in `gamedata/configs/items/outfits/o_backpack.ltx`. The legacy stash flow is in `item_backpack.script`. Start with those two files when checking which MO2 provider wins in Dev.
- Relevant engine paths include [slot definitions](../../src/xrServerEntities/inventory_space.h#L6), [actor take and drop](../../src/xrGame/Actor_Events.cpp#L27), [spawn attachment](../../src/xrGame/Level_network_spawn.cpp#L225), [parent hooks](../../src/xrEngine/xr_object.cpp#L461), and [offline switch](../../src/xrGame/alife_switch_manager.cpp#L75).
