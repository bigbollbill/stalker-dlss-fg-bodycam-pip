# Slop-Ray orientation

Start with the [shared working context](../../agent/working-context.md) when using the two-repo checkout. Read the subsystem source only as needed. The [inventory walkthrough](../grid_inventory_walkthrough.md) follows a real move between the two sides. The [backpack plan](../planning/nested-backpack-poc.md) describes proposed behavior.

## Find the live path

The [device loop](../../src/xrEngine/device.cpp#L758) advances frames. [CLevel::OnFrame](../../src/xrGame/Level.cpp#L1137) receives and drains gameplay messages before updating live objects. [ALife switching](../../src/xrGame/alife_switch_manager.cpp#L161) handles entities that may exist with no live representation on the current level. [Engine initialization](../../src/xrEngine/EngineAPI.cpp#L77) wires the built-in game module and renderer into this executable.

For an item move, start at [TransferItem](../../src/xrGame/script_game_object_inventory_owner.cpp#L617), follow the [server ownership update](../../src/xrGame/xrServer_process_event_ownership.cpp#L14), then inspect [live event dispatch](../../src/xrGame/Level.cpp#L456). For an inventory UI bug, follow [StartCarBody](../../src/xrGame/UIGameSP.cpp#L240) through its Lua callback before assuming the C++ menu is active.
