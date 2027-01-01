# Fork backlog

Add each proposed change to the table with its intended outcome and a way to verify it. Use `Planned`, `In progress`, or `Done` for status. For work that needs a design or test plan, add a Markdown file here and link it from the item. Record lasting architectural decisions in [docs/adr](../adr/).

Lead design documents with the player outcome and scope. Walk through the proposed behavior in order, using diagrams to show relationships and handoffs. Discuss alternatives and trade-offs alongside the design decision they affect.

| Work item | Status | Done when |
| --- | --- | --- |
| Set up change-scoped quality checks | Done | Clean edits pass locally, new lint issues and complexity regressions fail, and pull requests use the same command. |
| [Nested backpack POC](nested-backpack-poc.md) | Planned | The engine preserves a nested tree of real items across drops, level changes, and saves, and Lua renders and restores each backpack's grid. |
