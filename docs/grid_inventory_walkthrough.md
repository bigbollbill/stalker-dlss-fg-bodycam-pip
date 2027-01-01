# How the grid crate works in Anomaly

Follow a rifle from your inventory into a freshly spawned `grid_test_box`. The same interaction passes through an LTX object definition, the C++ engine, Anomaly's stock Lua inventory, and the new Lua grid script. The distinction that matters throughout is **who owns the item** versus **where the inventory window draws it**.

The implementation lives in [z_grid_test_box.script](../gamedata/scripts/z_grid_test_box.script). The C++ links below point to this fork. Links into `work/3dss-audit/stock-scripts` point to stock scripts extracted from the Dev install for reference. Those scripts are outside the fork and aren't shipped by the mod.

## 1. Spawn a crate

The debug spawner creates a game object from an LTX section. The new section inherits `inventory_box`, which supplies the engine class and stock box behavior. We give it a distinct section name for the Lua check and point it at a metal crate mesh already present in Anomaly's archives.

```ini
[grid_test_box]:inventory_box
$spawn = "devices\grid test box (6x5)"
visual = dynamics\box\box_metall_01.ogf
```

The engine factory registers `CInventoryBox` for the live game object and `CSE_ALifeInventoryBox` for its server representation. Two crates spawned from the same section are two objects with different IDs. The section identifies the type, the object ID identifies the crate, and the visual decides what you see in the world. The grid layout will be associated with the crate instance. [Crate LTX](../gamedata/configs/mod_system_grid_test_box.ltx) · [Engine factory](../src/xrServerEntities/object_factory_register.cpp#L425) · [Server entity](../src/xrServerEntities/xrServer_Objects_Alife.cpp#L2507)

## 2. Open it and follow the Lua handoff

When you use the crate, `CActor::ActorUse` sees an inventory box and calls `CUIGameSP::StartCarBody`. Before opening the C++ menu, `StartCarBody` calls the script function `actor_menu_inventory.CUIActorMenu_OnMode_DeadBodySearch`. Here is the control flow, with the surrounding C++ omitted:

```cpp
if (funct1(GO->lua_game_object()))
    return;

ActorMenu->SetInvBox(pBox);
// The native menu is initialized and shown below.
```

The stock Anomaly script sends the `ActorMenu_on_before_init_mode` callback. The stock Lua inventory handles it by opening `UIInventory` in loot mode and setting `flags.ret = true`. That return value ends the native path. This is why the first POC could spawn the crate and transfer items successfully without showing the grid we had implemented in C++. We had modified the native menu, while the live log showed `Register UI: UIInventory` from the Lua path. You can still find the earlier implementation in `InitGridBoxPane` and `CInventoryBox::PlaceGridItem`. The Lua POC instead calls the generic inventory bindings used by the stock Lua UI. [Use action](../src/xrGame/ActorInput.cpp#L538) · [C++ handoff](../src/xrGame/UIGameSP.cpp#L240) · [Stock callback](../../../../../Documents/Codex/2026-12-30/i-want-to-extend-this-project/work/3dss-audit/stock-scripts/scripts/actor_menu_inventory.script#L57) · [Stock Lua inventory entry](../../../../../Documents/Codex/2026-12-30/i-want-to-extend-this-project/work/3dss-audit/stock-scripts/scripts/ui_inventory.script#L62) · [Earlier C++ pane](../src/xrGame/ui/UIActorMenuDeadBodySearch.cpp#L155) · [Earlier C++ placement](../src/xrGame/InventoryBox.cpp#L152)

The Lua mod joins that existing menu. Anomaly discovers scripts with `on_game_start`. Our hook takes references to methods already on `ui_inventory.UIInventory` and wraps them once. Think of a wrapper as intercepting a virtual method call, doing a bit of work around it, then calling the saved implementation.

```lua
local reset, refresh = menu.Reset, menu.LMode_RefreshInventories

menu.Reset = function(self, box)
    set_box(self, box)
    return reset(self, box)
end
```

Here `self` is the current inventory window. `set_box` checks loot mode and the crate's section, then configures the existing left-hand widget, `self.CC.npc_bag`. It saves and restores the widget's previous stacking and sorting properties as you switch containers. The mod also makes the crate side ignore item-kind filters so an item occupying cells remains visible when you filter your own inventory. This approach avoids shipping a replacement copy of Anomaly's entire inventory script. It does depend on the stock inventory class and method names. Another mod wrapping the same methods can affect which wrapper runs first. [Lua startup discovery](../../../../../Documents/Codex/2026-12-30/i-want-to-extend-this-project/work/3dss-audit/stock-scripts/scripts/axr_main.script#L290) · [Stock loot initialization](../../../../../Documents/Codex/2026-12-30/i-want-to-extend-this-project/work/3dss-audit/stock-scripts/scripts/ui_inventory.script#L2075) · [Crate setup](../gamedata/scripts/z_grid_test_box.script#L138) · [Method hooks](../gamedata/scripts/z_grid_test_box.script#L224)

## 3. Build the layout from the actual contents

The Lua window retrieves the box's contents with `box:iterate_inventory_box(callback, nil)`. Lua code sees a game-object wrapper. Luabind maps the method to `CScriptGameObject::IterateInventoryBox`, which casts to `CInventoryBox`, walks its live item IDs, resolves each item through the level's object table, and calls Lua once per resolved item. Returning `true` from the callback stops the walk. The POC explicitly returns `false` to keep going.

```lua
box:iterate_inventory_box(function(_, obj)
    present[tostring(obj:id())] = obj
    return false
end, nil)
```

The ownership list answers **what is in the box**. The layout table answers **where inside the 6×5 area to draw it**. Loading the layout cannot create an item or transfer it into the crate. Reconciliation removes saved entries when the corresponding item is absent or its object name and section no longer match. [Lua binding](../src/xrGame/script_game_object_script3.cpp#L330) · [C++ enumeration](../src/xrGame/script_game_object_inventory_owner.cpp#L321) · [Lua reconciliation](../gamedata/scripts/z_grid_test_box.script#L58)

### From icon size to occupied cells

`dimensions` reads `inv_grid_width` and `inv_grid_height` from the item's config section through `SYS_GetParam`. The stock widget reads these same fields to size its icons. The config also has `inv_grid_x` and `inv_grid_y`, which select the icon in the texture atlas. Those values are unrelated to the item's position in the crate. The engine also exposes `get_inv_grid_rect()`. The POC follows the Lua widget's config path and uses the item object's ID to distinguish instances, so two identical medkits can have independent positions without any per-item script code. [Lua footprint lookup](../gamedata/scripts/z_grid_test_box.script#L9) · [Stock cached config lookup](../../../../../Documents/Codex/2026-12-30/i-want-to-extend-this-project/work/3dss-audit/stock-scripts/scripts/_g.script#L1716) · [Stock icon placement](../../../../../Documents/Codex/2026-12-30/i-want-to-extend-this-project/work/3dss-audit/stock-scripts/scripts/utils_ui.script#L540) · [Engine grid rectangle binding](../src/xrGame/script_game_object_script2.cpp#L117)

There are two related data structures to keep in mind:

| Structure | What it represents |
| --- | --- |
| `state.layout[item_id]` and `state.pending[item_id]` | Committed rectangles and reservations. Placement checks consult both, including while the widget is rebuilding or a transfer is in flight. |
| `bag.grid` and its cell objects | The stock widget's current occupancy and rendered items. `IsFreeRoom` checks these cells. `TakeRoom` marks them used and returns an area the stock widget knows how to draw. |

`hook_bag` wraps the widget's `FindFreeCell` method. It prefers the item's saved rectangle, tries a first-fit scan when needed, and hands the chosen area back to the stock widget. Disabling stacking makes identical objects follow the placement path individually. Sprite drawing, tooltips, and scrolling still come from the stock widget. The additional visible grid uses seven vertical and six horizontal UI statics, plus one reusable hover rectangle. [Placement hook](../gamedata/scripts/z_grid_test_box.script#L113) · [Grid drawing](../gamedata/scripts/z_grid_test_box.script#L79) · [Stock cell creation](../../../../../Documents/Codex/2026-12-30/i-want-to-extend-this-project/work/3dss-audit/stock-scripts/scripts/utils_ui.script#L1498) · [Widget occupancy](../../../../../Documents/Codex/2026-12-30/i-want-to-extend-this-project/work/3dss-audit/stock-scripts/scripts/utils_ui.script#L1771)

## 4. Drag the rifle and decide whether it fits

The stock widget already tracks drag state and calls `On_CC_DragDrop` at release. Our wrapper handles drops over the test crate pane. It gets the pointer in UI coordinates, subtracts the absolute origin of the **scrolling content**, accounts for horizontal screen scaling, and converts pixels into 1-based crate coordinates.

```lua
local step = bag.grid_size + bag.grid_line
local x = math.floor((cursor.x - rect.x1) / (step * utils_xml.screen_ratio())) + 1
local y = math.floor((cursor.y - rect.y1) / step) + 1
```

The rectangle test checks the crate boundaries and the other committed or pending rectangles. It ignores the moving item's own ID so you can slide an item into a new position that partially overlaps its old footprint. For a 4×2 rifle, starting at column 3, row 4 occupies columns 3–6 and rows 4–5. Starting at column 4 would reach column 7 and be rejected. The drag preview calls the same fit check. It changes the UI only. The drop handler makes the placement decision again at release. [Stock drag callback](../../../../../Documents/Codex/2026-12-30/i-want-to-extend-this-project/work/3dss-audit/stock-scripts/scripts/utils_ui.script#L1948) · [Cursor and preview](../gamedata/scripts/z_grid_test_box.script#L169) · [Fit check](../gamedata/scripts/z_grid_test_box.script#L24) · [C++ UI window bindings](../src/xrGame/ui/UIWindow_script.cpp#L230)

### Moving inside the crate

The crate already owns the rifle. The script removes the old widget cell, updates `state.layout`, and re-adds the item at its new position. No ownership event is needed. Closing and reopening the window later can rebuild the same layout from that record. [Drag handling](../gamedata/scripts/z_grid_test_box.script#L253)

### Moving from the actor into the crate

Here the item must change owners. Before calling the stock move handler, the mod reserves the destination rectangle in `state.pending`. Another item cannot claim those cells while the transfer is unresolved. Quick transfer uses first-fit. Stock **Move all** loops over the actor's items and calls the same wrapped `Action_Move` for each one.

```lua
state.pending[id] = { area = area, deadline = time_global() + 3000 }
```

Then stock `Action_Move` calls `On_Item_Exchange`, which calls `npc_from:transfer_item(obj, npc_to)`. Luabind maps this to `CScriptGameObject::TransferItem`. That C++ function currently accepts an item and a destination object. It sends a source release and a destination take using `GE_TRADE_SELL` and `GE_TRADE_BUY`. Those are event names reused for inventory transfers, including cases where you're placing a rifle in a crate for free.

```cpp
CGameObject::u_EventGen(P, GE_TRADE_SELL, object().ID());
P.w_u16(pIItem->object().ID());
CGameObject::u_EventSend(P);

CGameObject::u_EventGen(P, GE_TRADE_BUY, pForWho->object().ID());
P.w_u16(pIItem->object().ID());
CGameObject::u_EventSend(P);
```

There is no cell coordinate in that interface and no success result for a committed placement. On the box side, the take event adds the item's ID to `m_items` and sets the item's parent to the box. The Lua wrapper reconciles before the stock refresh runs. When the item appears in the crate's contents, its reservation becomes a committed cell. If it is still missing after three seconds, the reservation is released **on the next reconciliation**. This is a deadline checked during refreshes or subsequent actions, not a background timer. [Lua reservation](../gamedata/scripts/z_grid_test_box.script#L206) · [Stock move and exchange](../../../../../Documents/Codex/2026-12-30/i-want-to-extend-this-project/work/3dss-audit/stock-scripts/scripts/ui_inventory.script#L1087) · [Stock exchange call](../../../../../Documents/Codex/2026-12-30/i-want-to-extend-this-project/work/3dss-audit/stock-scripts/scripts/ui_inventory.script#L3442) · [Luabind registration](../src/xrGame/script_game_object_script3.cpp#L320) · [C++ transfer](../src/xrGame/script_game_object_inventory_owner.cpp#L617) · [Server event dispatch](../src/xrGame/xrServer_process_event.cpp#L88) · [Box ownership handler](../src/xrGame/InventoryBox.cpp#L29)

```mermaid
sequenceDiagram
    actor Player
    participant Lua as Lua loot window
    participant Engine as C++ transfer and box
    Player->>Lua: Drop rifle at column 3, row 4
    Lua->>Lua: Check footprint and reserve cells
    Lua->>Engine: transfer_item(rifle, crate)
    Engine->>Engine: Release from actor and add to crate
    Lua->>Engine: iterate_inventory_box on refresh
    Engine-->>Lua: Rifle is present
    Lua->>Lua: Commit rectangle and draw rifle
```

## 5. Reopen, save, and handle outside transfers

**Close and reopen.** The widget can be cleared and reconstructed. The Lua script retrieves the crate's separate layout table with `se_load_var`, enumerates its live contents again, and reapplies matching positions. It stores committed placements via `se_save_var` under `grid_test_box_layout_v1`. The crate is identified by its server object ID in that storage. Each placement is keyed by item ID and carries the item name and section as additional checks against stale entries. [State setup](../gamedata/scripts/z_grid_test_box.script#L138) · [Stock object storage](../../../../../Documents/Codex/2026-12-30/i-want-to-extend-this-project/work/3dss-audit/stock-scripts/scripts/_g.script#L2647)

**Save and reload.** `se_save_var` changes Anomaly's in-memory script state. It does not flush a file on each drag or refresh. Anomaly's normal save path can serialize that state into its `.scoc` companion file when script-state serialization is enabled. The code uses that existing path. The mock test verified reopening and placement recovery within the test harness. A real save/load round trip, object recreation, and changed item footprints across mod updates still need game testing. The current identity check compares name and section. It does not re-derive the footprint of every saved rectangle during reconciliation. [Stock serializer](../../../../../Documents/Codex/2026-12-30/i-want-to-extend-this-project/work/3dss-audit/stock-scripts/scripts/alife_storage_manager.script#L161) · [Identity check](../gamedata/scripts/z_grid_test_box.script#L20)

**Outside transfers.** A script can still call the engine's `transfer_item` directly. The crate will receive the item even when our visible grid is full, because the engine has no rule about that grid. The next refresh tries first-fit for an item with no saved position. If it cannot fit in the 6×5 area, the widget can draw it in an overflow row below the grid. Those rows aren't valid drag targets for deposits. **Take all** walks the actual box contents, so it can retrieve an item whose footprint is too wide for the entire stock pane to draw. [Overflow and fitting](../gamedata/scripts/z_grid_test_box.script#L102) · [Take all](../gamedata/scripts/z_grid_test_box.script#L279)

## 6. Where performance might become visible

**I don't expect Lua to be the limiting factor for one 6×5 crate.** That is a judgment from the code paths. We have no in-game timing measurements for this mod.

| When | Additional work in the POC |
| --- | --- |
| Opening the crate | Enumerate box items, reconcile saved rectangles, and populate the stock widget. The borders and highlight are allocated once for that widget and reused. |
| Inventory update while the crate is open | The wrapper calls the stock update, then tests whether it should show a preview. A visible drag over the crate adds cursor-to-cell conversion, one fit check, and a handful of C++ UI calls to move and tint the highlight. |
| Quick transfer | Reconcile membership, then scan for a first fit. A 1×1 item has at most 30 candidates. Each candidate is compared to committed rectangles and pending reservations. |
| Loot refresh | Enumerate the crate to confirm reservations and clear stale layout entries. The stock refresh then enumerates inventories to update the UI. This means the crate is walked twice on this path. |
| **Move all** | The stock loop tries items individually. Each inbound request repeats reconciliation and fitting, even when later items are rejected. A very large actor inventory can make this path more expensive than an ordinary drag. |

The first place I'd look for a hitch is repeated Lua/C++ crossings or widget work in a batch. Every enumerated item invokes a Lua callback, and querying item names, sections, cursor coordinates, and window bounds also crosses the binding layer. With a larger grid, the rectangle scan grows with the number of occupied and reserved placements. The current workload is bounded for normal placements in a single crate. Overflow created externally is a separate case and can increase enumeration and rendering work. [Lua update and transfer hooks](../gamedata/scripts/z_grid_test_box.script#L224) · [Stock refresh scheduling](../../../../../Documents/Codex/2026-12-30/i-want-to-extend-this-project/work/3dss-audit/stock-scripts/scripts/ui_inventory.script#L1293) · [Stock refresh](../../../../../Documents/Codex/2026-12-30/i-want-to-extend-this-project/work/3dss-audit/stock-scripts/scripts/ui_inventory.script#L2140)

To measure it, compare the same save with the Lua POC enabled and disabled. Record frametimes while the menu is closed, the crate is open and idle, and a drag moves across the grid. Separately time **Move all** from a full actor inventory. Aggregate measurements over many callbacks. Logging every pointer update can add more overhead than the code you're trying to measure. If a difference shows up, I'd first update the preview only when the cell, item, or occupancy changes, then reuse a single contents snapshot for reconciliation and batch planning. The strongest reason to extend the engine is to enforce **ownership and placement together**.

## 7. Reproduce the flow yourself

1. Launch Dev MO2 with the Lua crate mod enabled and open a fresh `grid_test_box`. Look for `[Lua grid] Installed grid_test_box loot hooks` and `[Lua grid] Open box=... size=6x5`.
2. Drag an item to an exact cell, then try an overlapping or out-of-bounds drop. Confirm that rejected items stay in their source inventory.
3. Slide an item within the crate, close it, and reopen it. That reposition should change the layout without an engine ownership transfer.
4. Quick-transfer duplicate items, then use **Move all** near capacity. Each item should occupy its own cells. Items that cannot fit should remain with the actor.
5. Save and reload, then recheck positions. Repeat with a second crate to exercise separate instance state.

```powershell
Get-Content 'D:\games\dev\appdata\logs\xray_joseph.log' -Tail 80 -Wait |
    Select-String -SimpleMatch '[Lua grid]'
```

The mock checks covered a drag into a pending rectangle, duplicate placement rejection, repositioning, reopening, a full grid, and recovery of overflow including an oversized item. The install was checked on disk. At the time of writing, interactive behavior in the actual game window and save/load persistence had yet to be verified.

For production, the same Lua UI could show a preview and submit a move with the expected source, destination, and requested coordinates. An engine extension would validate the footprint and commit ownership and placement together. It would also have to handle incoming engine transfers that carry no coordinates, through first-fit or a rejected move. The current POC shows how much of the experience can be implemented on the Lua side while leaving that engine contract open.
