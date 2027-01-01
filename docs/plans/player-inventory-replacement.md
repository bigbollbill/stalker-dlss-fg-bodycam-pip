# Replace the player rucksack pane

**Status** · Revised scope. Keep the stock Anomaly inventory window and its equipment widgets. Replace the rucksack region with the backpack and open-container views when the container backend is ready. The current overlay keeps vanilla panel positions.

## Entry point and boundary

Dev binds the inventory action to I. `CUIGameSP` handles `kINVENTORY` and calls `ShowActorMenu` after its normal actor checks. The resulting inventory entry calls `CUIActorMenu_OnMode_Inventory`, which dispatches `ActorMenu_on_before_init_mode` with mode `"inventory"`. The stock Lua listener calls the module's `start(mode, obj)` and marks the request handled. The same dispatcher receives distinct `"loot"`, `"trade"`, and `"repair"` modes. [Engine key path](../../src/xrGame/UIGameSP.cpp#L127) · [Stock inventory trace](../grid_inventory_walkthrough.md)

Use the existing `UIInventory` instance and its `Reset` mode boundary. In player inventory mode the storage host will occupy `CC.actor_bag.prof`'s original rectangle, relative to `player_dialog`. Capture it from the live controls because the 4:3 and widescreen XML have different widths. The stock `actor_bag` stays available until the new backend and any legacy item migration are ready. Preserve the stock lifecycle and mode paths for open, close, loot, trade, and repair.

```mermaid
flowchart LR
    Key["I / inventory action"] --> Menu["Stock Anomaly inventory window"]
    Menu --> Equipment["Stock equipment and belt widgets"]
    Menu --> Storage["Custom storage in the former actor bag region"]
    Equipment --> SlotActions["Existing slot and equipment actions"]
    Storage --> Moves["Lua fitting and native container moves"]
```

The Dev log contains both the hook-installation and first-open attachment markers for the earlier overlay. Verify the revised footprint visually on the next Dev run.

## Screen design

Keep the original two-column footprint on roughly the right two-thirds of the screen. The equipment panel stays where Anomaly puts it. The rucksack rectangle on the right becomes our storage pane. Leave the surrounding window, drop area, and stock equipment layout at their original coordinates.w

Inside the storage region, use a dark surface, stock item art, visible pocket boundaries, and a muted accent for active drop targets. Put the equipped backpack grid first. Open an inner pack below it in the same pane so the outer grid stays reachable. Choose cell size against the available width and height, with scroll support if both grids cannot fit at a given resolution. Keep slot captions lightweight. [Backpack-only storage design](nested-backpack-implementation.md#the-equipped-backpack-replaces-the-players-loose-item-storage)

## Data and interactions

Keep the stock equipment and artifact widgets, including their existing slot IDs, context actions, drop routing, and outfit checks. Gear-to-gear actions continue to use Anomaly's current handlers. For a drag across the custom storage boundary, map the stock slot or container cell to the actual item and proposed destination. Send pack ownership changes through the native request and commit cells after confirmation. Reuse stock item icons and tooltip data in the new grid. [Transfer and Lua UI design](nested-backpack-implementation.md#a-transfer-needs-an-explicit-completion-point)

## Integration order

1. Preserve the vanilla equipment and player-pane geometry in the existing overlay. Verify the stock drop zone and inventory-only captions.
2. Mount the custom host in the original `actor_bag` rectangle. Feed it the equipped pack and optional opened container. Test at both supported stock aspect ratios.
3. Map transfers between stock equipment slots and the custom grid. Keep stock equip eligibility and artifact limits. Verify a failed unequip or swap leaves the original placement intact.
4. Remove the visible player rucksack when the pickup, unequip, and legacy-save recovery paths pass in Dev. Verify that loot, trade, and repair still use their existing paths.
