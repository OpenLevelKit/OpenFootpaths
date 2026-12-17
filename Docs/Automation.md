# Automate Unreal dirt paths with MCP and Python

OpenFootpaths is free under MIT. Its Unreal Engine 5.9 editor module registers `OpenFootpathsEditor.OpenFootpathsToolset`. Blueprint, Python and MCP all call the same code. Packaged games use the runtime module and have no OpenFootpaths editor server.

## First connection

Use a disposable local level. In Unreal, enable Unreal MCP and use its local server controls to connect a client. Keep the server on loopback. Discover the toolset, inspect each live input schema and use `call_tool`. A fresh call to `ListFootpaths` gives the active world’s IDs. Repeat it when entering or leaving Play In Editor. The [machine-readable index](mcp-tools.json) is for discovery. The running editor owns the schema.

```json
{
  "toolset_name": "OpenFootpathsEditor.OpenFootpathsToolset",
  "tool_name": "ListFootpaths",
  "arguments": {}
}
```

Check both MCP errors and `structuredContent.returnValue.error` on a report. Stop on either. Positions are world centimetres. Field IDs identify actors in the active world. The capture ID identifies a specific reviewed route in the current editor level. A new capture or successful refinement replaces the previous ID.

## Tools

| Tool | Behavior |
| --- | --- |
| ListFootpaths | List fields and suggested world endpoints in the current Play or editor world. |
| CreateFootpathField | Create an undoable field in a visible, unlocked editor level. Stop Play first. |
| SampleFootpath | Read trips, wear, exclusion and recorded ground height at a world position. |
| ReplayFootpath | Apply 2 to 256 connected ground points to session wear. A point outside the field rejects the whole batch. |
| ExcludeFootpathDisk | Block or release a disk. Blocking erases the covered cells. |
| RegrowFootpaths | Advance recovery by a nonnegative number of seconds. |
| PreviewFootpath | Return linear knots for the live route between two worn endpoints. |
| CaptureFootpath | Retain one aggregate field and its chosen route through Stop. A successful capture replaces the previous review. |
| GetFootpathCapture | Inspect the captured route and its ID in the original level. |
| RefineFootpath | Recalculate on the captured field with new endpoints or a different threshold. Review the new ID. |
| KeepFootpath | After approval, consume a capture and add one editable spline to the original editor level. Undo removes it. |
| DiscardFootpath | Drop the current capture without writing a spline. |

## Python example

Run in an empty scratch level with Python Editor Script Plugin enabled. The first call creates an unsaved actor. These two paths go around a 1.55 metre obstacle. The expected result has positive Y near the center. The [complete test](../Tools/test_pcg.py) uses the same geometry and samples the kept spline with PCG.

```python
import unreal as ue

tools = ue.OpenFootpathsToolset
v = ue.Vector
field = tools.create_footpath_field(v(0, 0, 0))
assert not field.error
a, b = v(-800, 0, 0), v(800, 0, 0)
assert not tools.exclude_footpath_disk(field.id, v(0, 0, 0), 155).error
for y, passes in [(315, 16), (-315, 3)]:
    report = tools.replay_footpath(field.id, [a, v(0, y, 0), b], 60, passes)
    assert not report.error
preview = tools.preview_footpath(field.id, a, b, 1)
assert not preview.error
print(len(preview.points))
```

Use `tools.capture_footpath(field.id, a, b, 1)` to retain a snapshot. Check the returned points before a level edit. During Play, the capture belongs to the corresponding editor level. Stop Play and call `tools.get_footpath_capture()` to retrieve the review. After approval, pass the current `capture_id` to `tools.keep_footpath(...)`. Otherwise call `tools.discard_footpath(...)`. Neither operation saves the map. A capture lives in memory and ends when the editor closes.

## Prompt to copy

> In my disposable Unreal Engine 5.9 level, discover OpenFootpaths and inspect the live tool schemas. List fields and report their bounds. Use the suggested endpoints for a read-only preview. If it fails, sample both ends and explain whether traffic or an exclusion blocks the route. Ask before changing the field, replacing a capture or adding a spline. Leave the map unsaved.
