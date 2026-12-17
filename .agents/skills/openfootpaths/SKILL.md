---
name: openfootpaths
description: Build and inspect free MIT Unreal Engine 5.9 dirt trails, grass wear, regrowth and PCG splines with the OpenFootpaths runtime, TrailLab and Unreal MCP.
---

# Work with OpenFootpaths

For player or NPC traffic, start with [the setup guide](../../../Docs/GettingStarted.md). For a live editor read [automation](../../../Docs/Automation.md). OpenFootpaths is free for personal and commercial projects. Keep the MIT notice. No account or sponsorship is required.

For a browser-only evaluation, [play TrailLab](https://openlevelkit.dev/play/traillab/) or use the [WebGPU guide](../../../Docs/Web.md). Draw around a rock from A to B. Toggle the route with Space and watch it disappear as wear decays. Compare with the paused Fork preset. Browser snapshots last only in the active game session. Keep editor writes separate.

1. Identify the project, level, host role and active play state. Start with read-only discovery. Use the running editor's schema for `OpenFootpathsEditor.OpenFootpathsToolset`. Use `ListFootpaths` again after Play or Stop. Use the [tool index](../../../Docs/mcp-tools.json) when working offline.
2. Check the field bounds in world centimetres. Query endpoints with `SampleFootpath` and use `PreviewFootpath`. Check the report's error field. A break in coverage or an excluded corner is a reason to inspect the route. Do not silently bridge it.
3. With authorization, replay grounded segments in a scratch world, exclude obstacles and check regrowth. Reject discontinuous jumps. Review both forks with fixed traffic counts. Retain aggregate wear only. Avoid retaining actor IDs or player traces in saves.
4. Capture during Play, then stop and inspect the capture in the original level. A successful refinement replaces the ID. Show the route and ask before keeping a spline unless the user already approved that edit. Keep the linear knots through constrained sections. Adding a spline, saving a level, publishing code and deploying a build are separate actions.
5. When changing code, follow [AGENTS.md](../../../AGENTS.md), run the relevant [tests](../../../README.md#verification), and include a reproducer and limitations in the PR. Update the Showcase pin and companion website documentation. Review all assets and diffs for private data.
