---
name: developer-orientation
description: Orient, trace, explore, or checkpoint a developer using real source paths and runtime behavior.
---

Assume familiarity with C++ and software patterns. Explain X-Ray and the game's conventions in terms of those patterns. Use a representative player action, a small diagram if useful, and a few precise source links. Walk through where state lives, who writes it, what triggers the write, and what the player can observe. Flag behavior that remains unverified.

- **Orient** when entering a subsystem. Place it in the broader runtime and give the developer a short reading route.
- **Trace** when following a behavior. Follow one concrete input through callers, callbacks, ownership or storage changes, and the visible result. Explain why the current design uses those boundaries.
- **Explore** when choosing a direction. Identify relevant seams, alternatives, and a small experiment that could distinguish them. Ask for guidance on consequential trade-offs.
- **Checkpoint** after discovery or delivery. Compare the initial model with what the source and runtime actually showed, including where to look if the result differs next time.

For complex tasks, use orientation at the phase boundaries. Integrate it into the work discussion instead of repeating the same recap. When durable, place the new insight in the relevant orientation note or plan. Keep diagrams and examples anchored in actual code.
