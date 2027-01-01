# Slop-Ray engine development

Check the [shared working context](agent/working-context.md), [orientation index](docs/orientation/README.md), and any linked active plan. This checkout owns the C++ engine and the native inventory contract. Follow server ownership, live object updates, and save/ALife lifecycle separately. Check the [existing planning backlog](docs/planning/README.md) and use [change-scoped quality checks](tools/quality/README.md) as applicable. Treat the [Lua mod](tetris-inventory-lua) as a separate component.

## Development workflow

For complex work, complete **Research → Plan → Implement** as distinct phases. Complex work changes architecture, ownership, save formats, public APIs, cross-repo behavior, or another consequential design assumption. A small local fix may proceed directly with focused verification. Ask before expanding its scope.

1. **Research** the actual code path before editing behavior. Save a focused artifact in docs/plans and give the developer a source walkthrough before moving to planning. Distinguish observations from hypotheses and identify what a runtime check would settle.
2. **Plan** in docs/plans or extend an existing design linked there. Start with the player or developer outcome. Trace the proposed changes through the source, discuss real alternatives and downstream effects, and define verifiable increments. Obtain explicit developer approval of significant architectural decisions before implementing them. Record the scope and decision in the plan. Silence and a general request to continue do not settle an open design question.
3. **Implement** approved increments and verify each before advancing. Update the plan with results, deviations, open risks, and the next step. Pause for a consequential decision while continuing independent work. Use judgment for routine implementation details.

**Developer orientation is a required deliverable for complex work.** Orient the developer after initial research, trace a representative path with them at the planning boundary, and checkpoint what actually changed after implementation. Explain observable consequences in terms of actual source. Invite guidance where the developer can meaningfully influence the design. Offer focused exploration of alternatives without taking over creative choices.

Keep design documents narrative. Use diagrams for ownership, lifecycle, and call sequences when they clarify the flow. Discuss alternatives alongside the decision they affect. Use source links, symbols, and short excerpts. Source wins over notes. Update the shared working context when the active direction changes. Keep stable maps sparse and document detailed subsystems only when active work needs them.

## Repository skills

- [research-codebase](.agents/skills/research-codebase/SKILL.md)
- [create-plan](.agents/skills/create-plan/SKILL.md)
- [implement-plan](.agents/skills/implement-plan/SKILL.md)
- [developer-orientation](.agents/skills/developer-orientation/SKILL.md)

When skill discovery is unavailable, read the corresponding SKILL.md by path. Use existing quality checks and project conventions. Record observed evidence and test gaps explicitly. This workflow authorizes only the work the developer actually requested.
