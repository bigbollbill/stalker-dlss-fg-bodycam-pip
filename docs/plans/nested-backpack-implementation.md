# Nested backpack POC design

**Status** · Proposed for review. The current engine and Lua paths are linked below. The class names, binding signatures, and lifecycle changes are proposals awaiting implementation and in-game verification. This is the detailed design for both repositories. The [earlier concept note](../planning/nested-backpack-poc.md) records the initial design.

## Temporary diagnostics

Add debug logging before implementing the first native transfer. Correlate each move from Lua reservation through server ownership and live inventory updates to the final result. Log the item, expected and actual source, destination, old and new parent, and any rejection or rollback reason. For A-Life, record the root, captured edge count, restore and spawn counts, and any missing or mismatched edges. Log state changes and failures rather than polling or drawing every frame.

Gate the verbose traces behind a Dev flag. Remove the temporary probes and flag once transfers, streaming, and save/reload pass verification. Keep concise diagnostics for failures that still need to be actionable in normal use.

## The player interaction the POC must prove

Equip backpack A. Put a medkit in backpack B and drag the loaded B into A. Open B from A, drag the medkit into A's grid, and put it back in B. Drop A on the ground, move far enough away for A-Life to unload it, then return and pick it up. The player should recover the same three item instances with their contents and confirmed cell positions. A save/reload should preserve the same arrangement. Repeat the state check with a weapon whose condition and attachment provide observable evidence that the engine recovered the original item state.

Use one opt-in backpack section in the Dev profile. Each instance has a 6×5 interior, a 3×3 item footprint, and one icon per entity. Leave nesting depth uncapped in the POC. Walk ownership links iteratively and reject cycles, duplicate descendants, and mismatched live and server ownership before moving anything. Cover the actor, other test backpacks, the ground, and ordinary crates as endpoints. The new Lua views sit alongside the stock inventory and equipment UI. Rig items, full-screen replacement, rotation, quantity stacking, and NPC or trader use of test backpacks are later work.

### Why the crate prototype is a starting point

The crate demonstrates that Lua can draw a grid, reserve cells during a drag, and reconcile against real items. Its C++ container receives ownership events and stores direct child IDs. A stock wearable backpack has the opposite half of the behavior we need. It participates in pickup, slots, condition, and upgrades, but it lacks the crate's take/release logic for contents. The design combines those capabilities on the same carryable item, so the player can open a pack while it is equipped, inside another container, or dropped in the world. [Lua crate walkthrough](../grid_inventory_walkthrough.md) · [Live crate events](../../src/xrGame/InventoryBox.cpp#L29) · [Wearable backpack class](../../src/xrGame/ActorBackpack.h#L5)

## One real item tree, with a live view and a grid view

Put the authoritative relationship in the server entity fields X-Ray already uses. Each item has one immediate parent in `ID_Parent`. That parent's `children` vector lists the item ID once. A backpack can participate as an item in its parent's list and as the owner of its own children. The live backpack tracks direct child IDs so the level and Lua can enumerate the items currently available. Lua records which cells those children occupy. [Server entity fields](../../src/xrServerEntities/xrServer_Object_Base.h#L76) · [Server ownership event](../../src/xrGame/xrServer_process_event_ownership.cpp#L58) · [Crate iterator](../../src/xrGame/script_game_object_inventory_owner.cpp#L321)

```mermaid
flowchart LR
    subgraph S["Server after B moves into A"]
        Actor --> A["Backpack A"]
        A --> B["Backpack B"]
        B --> M["Medkit"]
    end
    S -->|"Take, release, or spawn events"| L["Live parent pointers and direct contents lists"]
    L -->|"Read one container's direct contents"| U["Lua view with item positions"]
    U -->|"Request native move between owners"| S
```

When B moves from the actor into A, the engine changes one **logical edge**. It removes B from the actor's child list, adds B to A's list, and changes B's parent ID. It updates the corresponding live memberships. The medkit still points to B, so there is no medkit transfer. Moving, equipping, or dropping A works by changing A's own placement or parent as appropriate. The layouts inside A and B are still keyed to those container instances.

An alternative is to have A own every descendant and let Lua virtually assign the medkit to B. That simplifies a query for A's entire contents, at the cost of requiring stock pickup, drop, scripted transfer, streaming, and save paths to consult a separate ownership map. A missed path can move B while leaving its medkit behind. Keeping direct ownership links makes a loaded B move the same way wherever it is placed.

### Give `InventoryItem` its own contents and event handling

`InventoryItem` is the new carryable-container class. The engine already has a `CInventoryItem` type, which provides ordinary item behavior and is used throughout the actor inventory. Keep that type as it is. Put `InventoryItem` between `CInventoryItemObject` and `CBackpack` so the test pack still passes the existing `CBackpack` equipment casts. A future plain carryable container can use `InventoryItem` directly. If a future rig needs an existing equipment base outside this hierarchy, share the contents handler through composition at that point. [Item object base](../../src/xrGame/inventory_item_object.h#L33) · [Backpack class](../../src/xrGame/ActorBackpack.h#L5) · [Equipment cast](../../src/xrGame/Actor_Movement.cpp#L734)

```text
CInventoryItemObject
    InventoryItem                 optional live contents behavior
        CBackpack                 existing backpack equipment behavior
            test backpack section enables contents through its factory ID
```

Keep the stock factory entry for `CBackpack` with `CSE_ALifeItem`. Add a test entry pairing `CBackpack` with a generic server marker such as `CSE_ALifeContainerItem : public CSE_ALifeItem`. In the POC, the test class ID enables the live contents behavior during `net_Spawn`. The default is disabled, so the stock backpack still delegates ordinary item events directly to its base. Rebind `CBackpack`'s `inherited` alias to `InventoryItem`. Its existing calls into `Load`, `net_Spawn`, and the equipment hooks continue down the inheritance chain. Test the new section's Lua classification and equipment behavior as well as the stock section. [Factory entries](../../src/xrServerEntities/object_factory_register.cpp#L361) · [Backpack setup](../../src/xrGame/ActorBackpack.cpp#L14)

The class has its own direct child IDs and its own take/release methods. These write the **live** state after the server has approved the edge change. Keep the methods private to the item and the native move coordinator. Lua sees copied snapshots and requests moves through the validated command. The sketch uses the crate's event payload as a reference and shares the engine's object lookup and parent primitives. It does not call the crate or actor inventory APIs to store a child. [Crate event payload](../../src/xrGame/InventoryBox.cpp#L29) · [Ordinary item event handling](../../src/xrGame/inventory_item_object.cpp#L90)

```cpp
// Proposed live handler. Factory registration and coordinator are separate.
class InventoryItem : public CInventoryItemObject {
public:
    BOOL net_Spawn(CSE_Abstract* entity) override;
    void OnEvent(NET_Packet& packet, u16 type) override;
    void net_Relcase(CObject* object) override;
    void net_Destroy() override;

private:
    bool ApplyChildTake(CObject& child);
    bool ApplyChildRelease(CObject& child, bool suppress_shell);

    bool contents_enabled_ = false;
    xr_vector<u16> child_ids_;
};

BOOL InventoryItem::net_Spawn(CSE_Abstract* entity)
{
    contents_enabled_ = entity->m_tClassID == CLSID_TEST_CONTAINER_BACKPACK;
    return CInventoryItemObject::net_Spawn(entity);
}

void InventoryItem::OnEvent(NET_Packet& packet, u16 type)
{
    if (!contents_enabled_) {
        CInventoryItemObject::OnEvent(packet, type);
        return;
    }

    switch (type) {
    case GE_OWNERSHIP_TAKE:
    case GE_TRADE_BUY: {
        const u16 child_id = packet.r_u16();
        CObject* child = Level().Objects.net_Find(child_id);
        if (!child || !ApplyChildTake(*child))
            Msg("! Container take could not apply owner=%u child=%u", ID(), child_id);
        return;
    }
    case GE_OWNERSHIP_REJECT:
    case GE_TRADE_SELL: {
        const u16 child_id = packet.r_u16();
        const bool destroying = !packet.r_eof() && packet.r_u8() != 0;
        const bool suppress_shell = type == GE_TRADE_SELL || destroying;
        CObject* child = Level().Objects.net_Find(child_id);
        if (child && !ApplyChildRelease(*child, suppress_shell))
            Msg("! Container release could not apply owner=%u child=%u", ID(), child_id);
        return;
    }
    default:
        CInventoryItemObject::OnEvent(packet, type);
    }
}

bool InventoryItem::ApplyChildTake(CObject& child)
{
    if (!contents_enabled_ || &child == this || !smart_cast<CInventoryItem*>(&child))
        return false;

    const auto entry = std::find(child_ids_.begin(), child_ids_.end(), child.ID());
    if (entry != child_ids_.end())
        return child.H_Parent() == this;  // Identical replay.
    if (child.H_Parent())
        return false;  // Source detach must already have been projected.

    child_ids_.push_back(child.ID());
    child.H_SetParent(this);
    child.setVisible(FALSE);
    child.setEnabled(FALSE);
    return true;
}

bool InventoryItem::ApplyChildRelease(CObject& child, bool suppress_shell)
{
    if (!contents_enabled_)
        return false;

    const auto entry = std::find(child_ids_.begin(), child_ids_.end(), child.ID());
    if (entry == child_ids_.end())
        return !child.H_Parent();  // Identical replay before a new attach.
    if (child.H_Parent() != this)
        return false;

    child_ids_.erase(entry);
    child.H_SetParent(nullptr, suppress_shell);
    return true;
}

void InventoryItem::net_Relcase(CObject* object)
{
    const auto entry = std::find(child_ids_.begin(), child_ids_.end(), object->ID());
    if (entry != child_ids_.end())
        child_ids_.erase(entry);
    CInventoryItemObject::net_Relcase(object);
}

void InventoryItem::net_Destroy()
{
    child_ids_.clear();
    contents_enabled_ = false;
    CInventoryItemObject::net_Destroy();
}
```

The live handler rejects a take if the child still has an owner. `H_SetParent` explicitly requires detaching the old live parent before setting a new one, and it invokes attachment hooks. Those hooks also handle visibility and physics on a real ground drop. The release passes the existing suppression hint for a transfer or teardown. A release can arrive before a deferred child spawn has produced a live object. Verify event ordering at this boundary during the spike. Log an unresolved take and keep the move pending or fail the projection check. Returning from `OnEvent` alone is insufficient evidence of success. [Parent hooks](../../src/xrEngine/xr_object.cpp#L461) · [Crate release reference](../../src/xrGame/InventoryBox.cpp#L56)

The actor's `m_pInventory` remains a pointer to its `CInventory`. A medkit in a wearable pack is in `child_ids_` and has the pack as its live parent. Its server parent lives on the retained medkit entity. The handler never edits `ID_Parent` or the server's `children` vector. The coordinator prepares that change and confirms both views before notifying Lua. When the player moves a loaded pack, the handler is called for the **pack's ID** at the affected endpoint. It never iterates the pack's contents to move them. [Actor inventory insertion](../../src/xrGame/Inventory.cpp#L150) · [Server ownership handler](../../src/xrGame/xrServer_process_event_ownership.cpp#L58)

## A transfer needs an explicit completion point

The crate's Lua prototype can reserve a cell, issue the stock `transfer_item` call, and wait until the box enumerates the item. This works as an observation mechanism. The stock binding sends a release followed by a take and returns no committed outcome. If the take fails after the release, polling can tell Lua that the item never arrived, but the source may already have changed. With nested packs, a failed move also has a subtree, an old slot or ruck placement, and weight accounting to preserve. [Stock transfer binding](../../src/xrGame/script_game_object_inventory_owner.cpp#L617) · [Crate reservation](../../tetris-inventory-lua/gamedata/scripts/z_grid_test_box.script#L206)

### Proposed Lua contract

```lua
local contents = inventory_children(pack_handle)
-- { revision, items = { { handle, section, is_container }, ... } }

local result = request_inventory_move(item_handle, expected_source, destination)
-- { status = "committed" }
-- { status = "rejected", reason = "source_changed" }
-- { status = "queued", request_id = id }
```

The read operation returns a copied list of direct children. Lua can use it after the call without holding pointers into a C++ vector. Revisions let open panes refresh when their direct membership changes. The write operation takes the expected source so that a delayed drop cannot move something another action already took. If the move needs to wait for the simulation or live events, return a request ID and publish a terminal result when both representations agree. Keep pending requests tied to the current session generation. A reload cancels old requests, and reopening the pane queries a fresh snapshot. Persistent keys are added when we prove disk-backed placements.

```mermaid
sequenceDiagram
    participant U as Lua drag
    participant N as Native move
    participant S as Server and A-Life
    participant L as Live inventories
    U->>U: Reserve destination cells, keep source placement
    U->>N: Move B from actor to A
    N->>N: Resolve handles, check access, ownership and cycles
    alt Request is rejected
        N-->>U: Rejection reason
        U->>U: Clear destination reservation
    else Request is admitted
        N->>S: Change B's immediate parent and update registries
        N->>L: Update the source, destination and affected weight
        N-->>U: Committed after both views agree
        U->>U: Remove source anchor and save destination anchor
    end
```

### What the native move has to guarantee

**Prepare.** Resolve the item and endpoints again on the simulation path. Confirm B is still under the claimed source. Use the owner chain to check whether the actor can still reach the root and whether a crate is closed or otherwise restricted. Apply the existing quest and pickup admission rules where they apply. Walk from the destination toward the root and reject the request if that chain reaches B. Walk the moved subtree and verify each parent and child in both ownership projections. The destination must not already occur in that subtree. A request with identical source and destination needs no ownership mutation.

**Apply and publish.** Capture the source placement and reserve destination admission before releasing. Apply the change to the server edge, A-Life bookkeeping, the old and new live contents, and any actor inventory slot or ruck entry. Publish success and post-move callbacks once the agreed parent and membership are visible. If a step can fail after release, restore the source edge, live membership, and original actor placement before reporting rejection. Verify that callbacks and saving cannot observe an incomplete move. Stock actor take and drop already update several of these fields and can call observers during the operation. The first native spike must establish which narrow helpers can be reused and where notifications need to move. If stock dispatch requires deferred steps, use a coordinator with an explicit pending state and rollback. [Actor events](../../src/xrGame/Actor_Events.cpp#L27) · [Actor take and drop](../../src/xrGame/Inventory.cpp#L150) · [A-Life graph attach and detach](../../src/xrGame/alife_graph_registry.cpp#L101)

**Cover other entry points.** Inventory moves that touch a test pack must go through the validated path or decline before the stock script sends a release. Audit both source and destination routes. Put structural validation on the server for attempted takes so changing the Lua caller cannot bypass the cycle and depth rules. Keep known internal spawn attachment functional. A normal pickup or ground drop of a loaded root should move the pack and preserve its child edges. Treat explicit deletion separately from A-Life teardown. Exposed discard actions should refuse a nonempty test pack until there is an explicit contents policy. [Event routing](../../src/xrGame/xrServer_process_event.cpp#L88) · [Server detach](../../src/xrGame/xrServer_process_event_reject.cpp#L38) · [Live actor admission](../../src/xrGame/Actor_Events.cpp#L57)

### Follow the ownership chain for weight

The actor's total currently sums `Weight()` for its direct inventory entries. A loaded pack's `Weight()` should add the shell and each direct child's weight. A child pack contributes its already-loaded weight, which counts the subtree once. A move between packs under the same actor conserves the actor's total. Taking a medkit from a world crate into an equipped pack changes the actor's weight even though the actor's direct list is unchanged. Find the affected actor through each endpoint's ancestor chain, recalculate once per affected actor, and invalidate the UI cache. The POC can walk the live subtree on demand before considering a separate cached subtree total. [Inventory weight calculation](../../src/xrGame/Inventory.cpp#L1092) · [Cache invalidation](../../src/xrGame/Inventory.h#L156)

## Stream a tree using a flat, parent-first snapshot

Suppose the player leaves A inside an ordinary crate. The subtree being unloaded starts at the crate. The current switch manager copies only that root's immediate child IDs, and `Perform_destroy` then detaches and tears down every descendant. A patch that only gives A an offline hook misses this case because the stock crate is the root of the switch. Before any teardown, capture all edges for affected roots at the shared A-Life boundary. Keep the stock path for roots with no test pack. [Current offline snapshot](../../src/xrGame/alife_switch_manager.cpp#L75) · [Recursive teardown](../../src/xrGame/xrServer_sls_clear.cpp#L9)

```text
Root: crate
Temporary array of { child_id, immediate_parent_id }

    (Pack A, crate)
    (Pack B, Pack A)
    (medkit, Pack B)
```

Append the root's children into a vector, then walk the vector by index and append each child's own children. Copy a row before appending to avoid holding a reference across vector growth. Check every reverse edge against the child's `ID_Parent` and use a visited set to detect duplicates or cycles before teardown. This produces parent-first order in linear time and temporary space. An array is useful here because rebuild only needs an ordered list of edges. The ownership model remains the same before and after the transition.

**Offline transition.** Capture edges while the tree is intact. Apply the existing A-Life control and saveability policies to decide which branches will be retained. A descendant whose parent is released must be handled with that branch's existing release policy. Run online teardown once. Under A-Life control, server entities remain allocated even after removal from the online registry. Resolve those retained entities by ID, restore their offline flags and reservations, and rebuild immediate links in parent-first order. The current allocator re-reserves the same numeric IDs on this path. The rebuilt links therefore use those IDs, while any previous live pointers are obsolete. Reuse the crate's existing graph and client-data bookkeeping without processing a child twice. Attached contents stay out of independent world-root processing. [Server entity lifetime](../../src/xrGame/xrServer.cpp#L899) · [Crate offline hook](../../src/xrGame/alife_dynamic_object.cpp#L238) · [ID allocator](../../src/xrGame/id_generator.h#L59)

**Online transition.** Derive the parent-first array again from the retained server tree. The crate spawns first, then A, then B, then the medkit. Each spawn uses the retained server entity and the existing graph and position inputs. The client uses the spawn parent ID to send a take event to the live parent. This rebuilds the pack's live child list just as it does for a crate. Use one spawn path per entity, including ordinary items alongside a loaded pack. Inspect the crate's direct-child loops during the spike and share their per-item behavior with the batch so those loops cannot skip or duplicate the descendants. Account for deferred client spawns before comparing server and live state. [Crate online hook](../../src/xrGame/alife_dynamic_object.cpp#L193) · [Existing-entity spawn](../../src/xrGame/xrServer_process_spawn.cpp#L130) · [Live attachment event](../../src/xrGame/Level_network_spawn.cpp#L225)

**While offline.** Ordinary stored items are passive. The crate or dropped pack can be considered for an online switch, while the retained child relationships describe what should return with it. The transition discards its temporary snapshot once the server entities hold the restored edges. [A-Life switch and scheduled passes](../../src/xrGame/alife_update_manager.cpp#L102) · [Attached-item switch handling](../../src/xrGame/alife_switch_manager.cpp#L161)

## Keep ownership persistence and cell persistence independent

A native save can already walk from roots through `children`, and the serialized entity record includes `ID_Parent`. First prove that the new class pair and existing save stream round-trip A, B, and the medkit. Verify the reconstructed parent links and item state before testing any cell coordinates. Test level transition separately, since its bring-up path can differ from an in-level switch and from loading a save. Use an existing pre-POC save as a compatibility control. [Object save traversal](../../src/xrGame/alife_object_registry.cpp#L48) · [Serialized parent ID](../../src/xrServerEntities/xrServer_Object_Base.cpp#L210) · [Load registration](../../src/xrGame/alife_storage_manager.cpp#L148)

Lua's saved anchors need to match the right logical items after reload. Start with session handles for the early live UI. For disk-backed placement, the proposed design uses stable string keys for each tracked container and item. A runtime ID identifies the current entity in a session, a durable key identifies the item in saved placements, and a session generation rejects stale requests. Keep those concepts separate even when the same IDs happen to survive an offline switch.

After native save/reload is proven, evaluate the optional versioned save chunk from the concept note. Write the allocator's next key and mappings for entities actually emitted by the object save pass. Resolve mappings against the decoded object set before exposing Lua snapshots, reject duplicate keys, and skip records the loader deliberately skipped. A save with no chunk should load through the legacy path. This keeps the regular item packet available for existing saves and stock tools while adding a separate compatibility check for the new chunk. The exact format remains open pending the native spike. [Save ordering](../../src/xrGame/alife_storage_manager.cpp#L78) · [Object loader and orphan handling](../../src/xrGame/alife_object_registry.cpp#L223)

Persist only confirmed anchors through the Lua save system. If a save occurs after the engine commits a transfer but before Lua records the target cell, the item should reload under its correct owner and be first-fit or shown in overflow. Exact recovery of the intended cell in that window would need a stronger persistence contract. Reconcile saved anchors against actual direct children first so stale layout entries can never create or resurrect items. [Crate layout save and reconciliation](../../tetris-inventory-lua/gamedata/scripts/z_grid_test_box.script#L54)

## Build the Lua UI around reusable container views

The UI references show an equipped item with its own contents panel and an example of one panel holding several independent groups of cells. For this POC, the player sees the stock equipment controls, a fixed grid for equipped A as their only general storage, and a second view when they explicitly open B. Keep A visible as a destination while B is open. Add the item-anchored hover preview after cross-pane drag works. Clamp the popup to the screen and keep it open while the pointer crosses from the backpack icon into its grid or a drag is active. Close it and release the view's runtime handles when the owning pack becomes inaccessible. A later inventory screen can place more of these views alongside equipment and other storage. [Lua crate hooks](../../tetris-inventory-lua/gamedata/scripts/z_grid_test_box.script#L224) · [Cursor-to-cell conversion](../../tetris-inventory-lua/gamedata/scripts/z_grid_test_box.script#L169)

Use the same open action for a test pack visible in an ordinary crate's pane. A dropped pack still uses stock pickup. If we expose direct inspection on the ground, it needs its own opt-in interaction entry point because the existing crate entry dispatches on the box type. Prove the world drop and pickup round trip independently of that shortcut.

### The equipped backpack replaces the player's loose-item storage

The active POC uses the equipped backpack for all ordinary carried storage. The actor still owns equipped items directly. The actor's `m_slots` stores the primary and secondary weapons, helmet, backpack, PDA, and devices such as the detector and torch. The artifact belt uses its own `m_belt` list and retains the outfit-dependent limit. The pack owns everything stored in its grid through its own direct child links. Rig remains a reserved UI position for this POC. [Inventory fields](../../src/xrGame/Inventory.h#L133) · [Slot identifiers](../../src/xrServerEntities/inventory_space.h#L6)

Keep `CInventory::m_ruck` in the engine for compatibility and other actors. In POC mode, the player's ruck is no longer a valid destination for loose items. Redirect the actual ownership routes before removing the stock player bag from the screen. A UI filter alone would let items accumulate out of sight. Keep existing crate and NPC storage. [Stock ruck insertion](../../src/xrGame/Inventory.cpp#L538) · [Script inventory bindings](../../src/xrGame/script_game_object_script3.cpp#L327)

- **Pickup.** If the player has no pack, picking up an eligible backpack can equip it directly in the empty backpack slot. Other loose pickups need an equipped pack and an available rectangle. Select that rectangle with the same Lua fit rules used for drags and submit the native move before stock pickup can insert into the actor's ruck. If there is no pack or no fit, keep ownership and position in the world. An explicit gear equip still uses the appropriate stock slot rules. [Stock pickup dispatch](../../src/xrGame/Actor_Feel.cpp#L266) · [Actor take](../../src/xrGame/Actor_Events.cpp#L57)
- **Unequip and equipment swaps.** Moving a PDA, device, weapon, helmet, or artifact out of its slot or belt uses the equipped pack as the destination. Check fit before removing the item. If the destination is full, leave the old equipment and any proposed replacement where they are. The equipped backpack itself requires a separate destination, such as a world drop. It cannot move into its own grid. [Stock ruck move binding](../../src/xrGame/script_game_object_script3.cpp#L332)
- **Other insertions and forced unequip.** Audit grants, purchases, looting, quick-use item lookup, outfit changes that disallow gear or reduce artifact capacity, and the native default-to-ruck placement. Establish what each does when no pack has room before enabling backpack-only mode. If a pre-POC save already has loose actor items, reconcile them through a visible recovery or migration action before hiding the stock bag. A consumed reward, money debit, or equipment swap must not leave an unreachable item in the actor's ruck.

### Group geometry and cell occupancy

Describe each container section as an ordered list of grid groups. A backpack supplies one 6×5 group. A future rig can supply differently sized pockets. The groups contain screen-independent cell coordinates. The view decides where each group appears on screen, so moving a pocket on screen preserves the coordinates of the items inside it. Every contents item still has the wearable container as its immediate engine parent.

```lua
-- Data selected by the item section
local backpack = { { id = "main", columns = 6, rows = 5 } }
local grouped_fixture = {
    { id = "left", columns = 1, rows = 2 },
    { id = "right", columns = 2, rows = 2 },
}

-- Saved for one item inside one instance of the container
layouts[container_key].placements[item_key] = { group = "right", x = 1, y = 2 }
```

Give each group a flat occupancy array indexed by `(y - 1) * columns + x`. Rebuild it from valid anchors plus in-flight reservations. Validate a drop against one group and the item's footprint from config. A 2×1 item can fit at the top of the 2×2 right pocket. It cannot fit in the left pocket or span the gutter between both. A rectangle list could support 30 cells by scanning other rectangles on every fit check. Deriving occupancy from the anchors makes each hover check touch only the cells the item would cover. Rebuild when a layout, reservation, or contents revision changes. For first-fit, iterate groups in descriptor order and cells row by row with a deterministic item order. Keep valid saved anchors if a group changes size, then reflow unplaced children and expose any remainder in overflow. [Crate fit and first-fit functions](../../tetris-inventory-lua/gamedata/scripts/z_grid_test_box.script#L29)

### Separate the stock menu adapter from the grid model

The grid model takes the descriptor, direct child records, known item footprints, anchors, and reservations. It can compute fit and reconcile contents without an X-Ray widget. The container view draws occupancy, anchors, and previews, and maps the pointer to one visible group-local target. The stock menu adapter coordinates equipment and pane lifetimes, routes drags, and calls the native operation when the container keys differ. Keep pending reservations outside the widgets so a transfer can finish after a pane closes. Confirm that the active Anomaly Lua inventory supplies these hooks in Dev. [Crate reconciliation](../../tetris-inventory-lua/gamedata/scripts/z_grid_test_box.script#L58) · [Stock menu integration trace](../grid_inventory_walkthrough.md)

For an in-container move, commit a new anchor after fitting. The same logic handles a future rig item moving between pockets. For B-to-A, keep the source occupied and reserve a target rectangle in A while the engine runs the transfer. On success, remove the source anchor and commit the target. On rejection, clear the reservation and leave the source anchor in place. On a missed result or a reopen, query live contents and reconcile. Maintain one icon per real entity and let the player retrieve overflow items through the same native move path.

The POC makes group geometry and fitting a Lua rule for player drags. A structurally valid external insertion can still leave an item in overflow. If future gear needs capacity or item-type filters enforced for every insertion route, decide how to apply that policy at the native admission boundary. Grouped cells alone require no additional native ownership or save fields.

## Implementation and verification

1. **Start with an empty test backpack.** Verify factory and config registration through the normal spawn route. Equip and unequip it, inspect bonuses, change condition, drop and pick it up, and check a stock pack as a control. This isolates compatibility problems before any contents logic runs.
2. **Exercise the native command through a debug caller.** Prove actor → B → actor and B → A with the same medkit, then put the loaded B in A. Log the item, expected and final owner, and result when a move changes state. Verify server parent and children, live parent and lists, and actor weight. Test self-nesting, placing a pack inside a descendant, a chain greater than five containers, a locked destination, stale or repeated requests, and a forced late failure. The actor's old slot or ruck placement must survive a rejection.
3. **Verify every lifetime boundary.** Test a dropped loaded pack and a stock crate holding a loaded pack next to an ordinary item. Use switch logs to confirm an actual offline/online cycle, then verify parent links, instance state, and membership counts. Run a level change and two native save/reload passes, separately. Check that a pre-POC save still opens.
4. **Connect the Lua screen.** Verify the equipped and nested panes are simultaneously usable, drag from B to A and back, check direct equip with no backpack and pickup and unequip with a full backpack, and test a full grid, overflow retrieval, close during a transfer, and no auto-grouping. Run the same fitting and hit testing against a synthetic two-pocket descriptor. A drop across the gutter fails, a move between pockets sends no native request, and screen rearrangement preserves group-local anchors.
5. **Close the persistence and regression checks.** Verify saved positions with the selected key scheme on a save/reload, alongside ownership and gameplay state. Exercise standard crate, actor, equipment, pickup, and drop interactions in Dev. Record the tested builds, profile, exact reproduction steps, and any differences from the design.

**Review points.** The proposed baseline is an opt-in `InventoryItem` base for carryable containers, one validated native move path, temporary flat streaming records, and Lua-only fitting with overflow. The first native spike needs to settle how the commit boundary fits existing callbacks. The save spike needs to settle whether the optional stable-key chunk is justified and compatible. The grouped UI test fixture verifies the rig-shaped layout without introducing a rig item class.
