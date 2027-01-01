# Lua inventory orientation

Start with the [shared working context](../../../agent/working-context.md) in the two-repo checkout. This repo owns the Lua prototype. Its engine sibling owns the native entity and transfer APIs.

The [crate script](../../gamedata/scripts/z_grid_test_box.script) wraps Anomaly's existing inventory methods. Follow on_game_start into the drop hook, then reserve and reconcile. A drop within the same crate redraws a cell. A transfer into it requests a native move and waits for membership to show up before committing the reservation. The saved layout remembers coordinates, while real membership comes from the engine. Read the [inventory walkthrough](../../../docs/grid_inventory_walkthrough.md) for the end-to-end trace in the paired checkout.
