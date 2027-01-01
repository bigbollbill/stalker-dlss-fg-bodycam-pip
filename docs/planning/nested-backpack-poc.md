# Nested backpack POC design

**Status:** Proposed.

See the [code-level implementation plan](../plans/nested-backpack-implementation.md) for the class, move, streaming, persistence, and UI checkpoints.

## Player experience

A player puts a rifle inside backpack B, then places the loaded B inside backpack A. When they drop A, walk away, and later pick it up, they can open both packs and find the same rifle in B with its condition and attachments intact. The same arrangement survives saving and reloading. An item the player moves within B stays in its new cell when the pane closes and reopens.

The test uses one opt-in backpack section with a stock model. Each pack has a **6×5 interior** and a **3×3 footprint** when carried. The first build allows three levels of backpacks to test that the tree works beyond one level. Rotation, folding, capacity bonuses, quantity stacks, NPC and trader use, and multiplayer are outside this test. Existing actor inventory, equipment, and world-box interactions should continue to work as they do today.

## Design

The backpack is a real carryable item that can own other real items. Slop-Ray handles the ownership change when the player moves an item between containers. The existing Anomaly Lua inventory opens a backpack pane, uses item config dimensions to decide how to place icons, and remembers positions. Repositioning an item within its current backpack changes only the Lua layout. Transferring it to another backpack changes the engine's ownership tree.

The POC keeps fit as a Lua gameplay rule. A normal drag rejects an item that cannot fit. A script deliberately using the native move API can put a structurally valid item in a full backpack, so the UI needs a recovery list for real children without a valid cell. Whether capacity should govern every route into a container is an open design decision.

### A loaded backpack moves as a subtree

```mermaid
flowchart LR
    subgraph Before["Before moving backpack B"]
        Actor1["Actor"] --> A1["Backpack A"]
        Actor1 --> B1["Backpack B"]
        B1 --> R1["Rifle"]
    end
    subgraph After["After moving backpack B into A"]
        Actor2["Actor"] --> A2["Backpack A"]
        A2 --> B2["Backpack B"]
        B2 --> R2["Same rifle"]
    end
    Before -->|"Change B's parent"| After
```

Use the server entity's existing `ID_Parent` as the authoritative ownership edge and the owner's `children` vector as the reverse index. Moving B removes its edge from the actor and adds it under A. The rifle's edge stays under B. If the actor drops A, A becomes a world root and its descendants stay below it. The actor's direct inventory must never also contain the rifle as a separate entry.

The proposed live class is `InventoryItem : CInventoryItemObject`. `CBackpack` derives from it to retain its equipment behavior. The test factory entry enables the contents handler and pairs the backpack with a generic `CSE_ALifeContainerItem` server representation. The new handler tracks only direct live child IDs. It can also serve future carryable containers and rigs. [Class and event sketch](../plans/nested-backpack-implementation.md#give-inventoryitem-its-own-contents-and-event-handling)

**Why keep the existing graph?** The current save traversal already follows child lists. A second backpack-to-items ownership map would be convenient to query from Lua, but drop, save, destroy, and ALife switching would all have to update two independent sources of truth. A parent-only representation would avoid maintaining a reverse index, at the cost of scanning objects or building that same index whenever the game opens a bag. For small packs, the existing vector of direct children makes listing and removing items straightforward. The move path must keep both directions consistent. [Object save traversal](../../src/xrGame/alife_object_registry.cpp#L48)

Walk up the destination's ancestors to reject self-nesting and cycles. Check the depth of the entire incoming subtree, including the descendants of B, before admitting it under A. Start with on-demand subtree weight and depth at this scale. When an item changes owners, invalidate weight for both ancestor chains and update the actor cache if either tree belongs to the actor. A move between two carried packs preserves the actor's total weight. Picking up a loaded pack from the ground adds the full subtree weight once. [Actor weight calculation](../../src/xrGame/Inventory.cpp#L1092) · [Inventory invalidation](../../src/xrGame/Inventory.h#L156)

### A drop across panes is a request, then a commit

```mermaid
sequenceDiagram
    actor Player
    participant UI as Lua inventory
    participant Move as Native move command
    participant World as Server and live inventory
    Player->>UI: Drop loaded B into A
    UI->>UI: Check fit and reserve cells in A
    UI->>Move: Request move of B from actor to A
    Move->>World: Resolve handles and validate source, access, and depth
    alt Request fails
        Move-->>UI: Rejected with reason
        UI->>UI: Release reservation and keep source position
    else Request is valid
        Move->>World: Change B's parent and update both owners
        World-->>Move: Ownership and live view agree
        Move-->>UI: Committed with new owner revisions
        UI->>UI: Publish destination placement and refresh panes
    end
```

The proposed read interface, `inventory_children(owner)`, returns a copied snapshot of direct items with their current handles, stable keys, sections, and the owner's contents revision. Opening a child pack issues a separate read. Lua can retain the snapshot without retaining C++ pointers into the inventory. The proposed write interface, `request_inventory_move(item, expected_source, destination)`, returns a committed result, a rejection, or a request ID for a queued result. A queued result carries the item key, old and new owners, outcome, and final revisions when it completes. Lua can refresh a snapshot if the pane missed that notification.

A request also carries the current load generation. The server resolves references again on execution and checks the expected source, access to the container root, destination admission, and tree safety. Replaying a request ID should correlate to the original result. A separate request that competes for the same item, its ancestor, or an endpoint whose access changed must be rejected or deferred. Revisions help Lua refresh stale views. Actual owner and access checks still run on the server.

Prefer a dedicated native command on the authoritative simulation path. The stock `transfer_item` binding emits a release event and a take event. A Lua call that completes tells us those events were dispatched. A refusal on the destination side can arrive after the source has already released the item. The dedicated command should reserve admission before release, then coordinate the server edge, ALife registration, actor slots, and live item lists. If execution fails after it has started, restore the source before publishing failure. A save or gameplay callback should see a completed tree. [Stock transfer event pair](../../src/xrGame/script_game_object_inventory_owner.cpp#L617) · [Single-player attach and detach callbacks](../../src/xrGame/Game_Sv_Single.cpp#L93) · [ALife graph hooks](../../src/xrGame/alife_graph_registry.cpp#L101) · [Actor admission](../../src/xrGame/Actor_Events.cpp#L27)

The larger alternative is a native coordinator around the existing event pair. It would reuse more of the event delivery code, at the cost of explicit admission reservation, rollback, and deferring observers while a move is incomplete. Spike actor → backpack and back first to find which existing helpers can be reused without emitting duplicate notifications. Keep a result pending until the live inventory has caught up. Run existing Lua veto hooks where appropriate before submitting a move and report a post-move notification once. Ordinary inventory operations should stay on their existing path. Calls that target the new container type need an explicitly supported route or a safe rejection.

### The Lua pane keeps positions and reservations

Open the equipped test backpack beside the stock Anomaly inventory. A nested pack opens in a second view so the outer pack stays available as a drop target. Both panes use the same Lua grid view. A backpack supplies one rectangular group and a future rig can supply several separate pockets while using the same ownership and transfer contract. Close the pane when the root is no longer accessible or the session changes. [Lua UI implementation plan](../plans/nested-backpack-implementation.md#5-build-the-lua-foundation-for-the-inventory-ui) · [Crate helpers](../../tetris-inventory-lua/gamedata/scripts/z_grid_test_box.script#L15)

Store committed placements by backpack key and item key. Each anchor stores a stable grid-group ID and one-based coordinates relative to that group. Width and height come from the current item definition, so a changed footprint can invalidate a saved cell cleanly.

```lua
layouts[pack_key] = {
    schema = 1,
    placements = {
        [rifle_key] = { group = "main", x = 2, y = 1 },
        [inner_pack_key] = { group = "main", x = 1, y = 3 },
    },
}
```

For each grid group in the visible pack, build a flat occupancy array with index `(y - 1) * columns + x`. A cell is empty, occupied by an item key, or reserved by an in-flight move. Keep the pending request and its proposed rectangle in transient Lua state, including if the pane closes. Until a cross-container move commits, leave the source cells occupied and reserve the destination. On rejection, release the reservation. On success, remove the source placement and record the destination. A same-pack move just checks fit, updates the saved rectangle, and redraws.

A rectangle map alone would be enough to fit 30 cells and simplest to save, but each hover or first-fit candidate would scan saved and pending rectangles. A flat array derived from those rectangles lets each candidate inspect only the cells it would cover. Rebuilding 30 cells after a change is cheap and avoids keeping a second persistent representation in sync. Row bit masks are another option for much larger grids, with extra bookkeeping for reserved cells and identifying the item under the pointer. For the POC, choose the map plus derived array. Rebuild on an actual inventory revision or a placement change. Recalculate the drag preview when the pointer enters a new cell, the held item changes, or occupancy changes.

### The save preserves ownership and placement independently

```mermaid
flowchart LR
    subgraph Save["When the game saves"]
        Tree["Server objects and parent links"] --> Native["Native save and stable item keys"]
        Cells["Confirmed Lua placements"] --> Script["Script save data"]
    end
    subgraph Restore["When the player reloads"]
        Native --> Objects["Load parent tree and bind current item handles"]
        Script --> Notes["Load saved placement notes"]
        Objects --> Reconcile["Match direct children by stable key"]
        Notes --> Reconcile
        Reconcile --> Grid["Replay legal cells and first-fit remaining items"]
    end
```

A **runtime object ID** is a handle for this simulation. A **persistent item key** identifies a logical item across saves and ALife remapping. A **load generation** distinguishes outstanding requests from an earlier loaded world. A **contents revision** tracks changes to one owner's direct children. Keep these separate, and expose durable keys as strings in Lua so full-width integers can round-trip. The crate streaming path re-reserves the same numeric IDs while recreating the live objects. Keep the durable key separate from a runtime handle so saved layouts can survive a reload and runtime ID reuse. [A-Life switch](../../src/xrGame/alife_switch_manager.cpp#L75) · [ID allocator](../../src/xrGame/id_generator.h#L59)

For a first persistence spike, use an optional versioned chunk in the same native save stream. Write a version, next-key counter, and `saved_object_id → persistent_key` entries for tracked objects actually emitted by the object registry. Read it against that same decoded object set before publishing inventory snapshots. If it is absent, load as an existing Slop-Ray save and allocate keys when needed. Reject malformed or duplicate identities, and skip a saved mapping for an entity the loader deliberately skipped. The allocator must not reuse a loaded key. This format and the hook into the current stream are proposed and need a compatibility test. [Save and load ordering](../../src/xrGame/alife_storage_manager.cpp#L78) · [Object registry loader](../../src/xrGame/alife_object_registry.cpp#L243)

Using runtime IDs alone would make a session-only spike simpler, but ID remapping and reuse make them unreliable keys for saved layout. Storing the key directly in each serialized item record is another reasonable design. It keeps identity next to the item, while a backpack-only field cannot identify the ordinary rifles or medkits inside it. Extending the common item packet would require reviewing version gates and Slop-Ray's spawn-pack parser, which expects a particular format. The optional chunk avoids changing every item packet. It adds an explicit mapping step on save and load. [Existing item serialization](../../src/xrServerEntities/xrServer_Objects_ALife_Items.cpp#L87) · [Version-dependent spawn-pack parser](../../src/xrGame/spawn_packs.cpp#L24)

The Lua script saves confirmed anchors through Anomaly's script save system. On reload, keep only anchors for the engine's actual direct children, replay positions that still fit in a deterministic order, then first-fit new or unplaced children. A save can capture a committed ownership change before Lua has recorded the exact destination cell. The POC should retain the item and recover with first-fit. Exact cell recovery in that window would justify a durable placement journal or engine-stored coordinates in a later design.

### Dropping and streaming a loaded pack

The hard lifecycle case is the entire tree switching offline and returning. Review the world box code, which explicitly walks its immediate children, and the shared ALife switch code, which has paths that assume a creature parent. Capture a flat list of all descendant IDs and their immediate parent IDs at the shared switch boundary. Restore the retained server edges and recreate live objects parent-first, including when a stock crate is the root. Treat going offline as a lifecycle transition. For deliberate gameplay deletion, block disposal of a nonempty pack through the exposed actions in the POC and audit forced destruction paths so none can orphan the descendants. Verify a level transition with the loaded tree as well as a drop and pickup on one level. [World-box switching](../../src/xrGame/alife_dynamic_object.cpp#L193) · [ALife switching assumptions](../../src/xrGame/alife_switch_manager.cpp#L161)

## Implementation order and completion evidence

1. **Prove native ownership without a custom UI.** Through a debug script, put a rifle with a known condition and attachment in B, then nest B in A. Confirm that A owns B, B owns the same rifle, and the actor sees only direct children. Test a third backpack level and reject self-nesting, descendant cycles, and a move beyond the depth limit. Record item keys, parent keys, subtree counts, and results on state changes.
2. **Prove lifecycle and failed transfers.** Drop and recover A, switch it offline and online, save and reload twice, and cross a level. Check identity, attachments, condition, and total weight at each step. Test an unavailable destination, stale source, duplicate request, and a failure around client projection. Verify there is one owner and no loose or duplicated child after each result.
3. **Add the Lua pane.** Open the equipped pack, move items between the actor pane and the pack, open a child pack, and go back. Test overlap, out-of-bounds, and full-grid drops. Reposition within B and verify no ownership event. Close the pane while a transfer is pending, then reopen and reconcile. Exercise missing or invalid saved anchors and the overflow recovery list.
4. **Check regression behavior in Dev.** Use a disposable single-player save. Verify normal inventory, world boxes, and scripted moves through their usual paths. Open an existing save predating the POC. Verify that actor pickup and drop count the nested weight exactly once and that ordinary ALife unload preserves the full tree.

## Decisions before expanding scope

**Capacity across scripts.** The proposal keeps fit in Lua for the POC. If every ingress must obey capacity, decide how the native move command receives or evaluates an admission rule. That policy needs to cover callers that supply no coordinates. It can be added while keeping previews and the inventory window in Lua.

**Persistence scope.** Prove live ownership before choosing the final identity serialization. A session-only spike gets us to a drop and pickup test sooner. Save/reload requires the native tree and the stable key design to pass together before we can count it as verified.

**Quantity stacking.** Nesting keeps two backpacks as two independently owned entities. Grouping multiple existing items into a UI cell preserves each item's state, and Lua can often handle that display behavior. A stack represented by one item with a quantity needs native merge and split operations, stack limits, and rules about compatible state. Lua can select the target, render counts, and collect the requested split quantity. Choose which representation a given item family needs after nesting works.
