---
name: research-codebase
description: Research an existing code path before changes, tracing responsibilities, state, and runtime evidence for a complex task.
---

Start from the normal player or caller entry point. Trace it through actual dispatch, state changes, and observable output, including async handoffs and alternate paths that affect the result. Resolve which checkout, profile, or build was observed when relevant. Prefer symbols and source excerpts with file and line anchors. Verify assumptions before treating a similar-looking path as active.

For complex work, write a focused research note in docs/plans. State the question, the observed flow, its constraints, and tests that would resolve remaining uncertainty. Label conclusions as source-backed, runtime-observed, or inferred where it matters. Close with the design points the developer can influence. Orient them using the developer-orientation skill before drafting a solution. Leave implementation to its phase.
