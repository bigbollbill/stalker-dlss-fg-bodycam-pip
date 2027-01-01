# Tetris Inventory working context

Read this on resumption, then open only the plan and source needed for the current task. Verify branch, active build, and runtime assumptions against the working tree. This is a compact handoff, not a second source of truth.

## Where to start

- [Engine fork](../AGENTS.md) contains Slop-Ray and the native ownership investigation. [Lua repo](../tetris-inventory-lua/AGENTS.md) contains the standalone crate prototype.
- The [implementation plan](../docs/plans/nested-backpack-implementation.md) describes native ownership, A-Life snapshots, and the Lua UI. The [tracker](../docs/plans/backpack-poc-tracker.md) records shipped increments and pending game checks.
- [Engine orientation](../docs/orientation/README.md) and [Lua orientation](../tetris-inventory-lua/docs/orientation/README.md) point to short source traces.

## Findings that changed the design

- Anomaly's Lua inventory intercepts the C++ loot entry point. The native crate POC loaded the mesh and transferred items while the Lua screen bypassed the C++ grid pane. Verify the live entry point before changing a plausible implementation.
- The standalone Lua POC wraps the live loot screen for one test crate. It fits and draws cells, reserves incoming positions, reconciles against real contents, and stores layout in script save state. Mock tests and installation were checked. Live UI behavior and a real save/load round trip were still unverified.
- Slop-Ray uses a live object and a server-side entity. The server tracks parent and children even in single-player. The current transfer binding sends release/take events. A locally dispatched request is different from a confirmed ownership change and a refreshed UI.
- Direction from the developer: independently design native entity ownership and stacking primitives with the inventory UI and interaction in Lua. Prototype nested real backpacks first. Avoid using Squared Away's recreate-on-withdraw design as our design. Its archive audit showed Lua packing and later native carryable containers, which clarified the boundary.
- Explore whether fit must govern external scripted moves, how durable keys survive ALife remapping, and how to atomically admit a native move. Quantity stacking and nesting are separate problems. Keep where-to-look references in orientation and decisions in the active plan.

## Published checkpoint

The hotfix feature branch contains the native engine changes and a snapshot of the sibling Lua checkout at 440b293 under [tetris-inventory-lua](../tetris-inventory-lua). Use that folder as the root of a separate MO2 mod. The snapshot can be refreshed from the Lua checkout when changes are ready to publish. No generated build or local game files are needed to reproduce the source state.

The active Dev build uses the Slop-Ray v0.8.1 hotfix. See the tracker for the remaining gameplay checks.
