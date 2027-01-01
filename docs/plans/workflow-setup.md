# Development workflow setup

## Research

The project has two Git roots. The engine checkout already has a backlog, design-document guidance, change-scoped quality checks, and an in-progress backpack plan. The Lua checkout contains the crate POC. No repository agent instructions, skills, or hooks were found in either checkout. The existing engine changes and the untracked design notes are separate work.

HumanLayer's approach compacts discovery into research, planning, and implementation artifacts and puts human review at decisions that are costly to reverse. The project adds a mandatory source-oriented walkthrough at those boundaries. [Advanced Context Engineering](https://www.humanlayer.com/blog/advanced-context-engineering)

## Decision and rollout

The developer confirmed that the workflow applies to the whole project, with different guidance for engine and Lua work. Put discoverable skills in both repos, keep task artifacts in the repo leading the work, and keep the cross-repo resume point beside the repos. Use instruction-based review gates first. A future hook should check an observable artifact or status and solve a demonstrated problem.

The setup is documentation-only. The nested-backpack design remains proposed. Review its open engine boundaries before gameplay implementation.

## Verification

Both checkouts have all four skills and resolvable local documentation links. The engine ignore file explicitly allows the skills directory so Git can include it. The working context is local to the project folder. Reviewed the changed-file lists for gameplay changes.
