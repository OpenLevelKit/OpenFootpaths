# OpenFootpaths

**Walk it in Play mode. Keep the path in the editor.**

OpenFootpaths is a free MIT plugin for dynamic dirt paths and interactive grass in Unreal Engine 5.9. Player and NPC traffic wears a trail across a Landscape or a mesh. Grass grows back when the traffic moves elsewhere. Pick two worn endpoints and keep a connected route as an editable Unreal spline for PCG.

OpenFootpaths is part of [OpenLevelKit](https://openlevelkit.dev/). Personal and commercial use is free. Sponsorship is optional. See the [license](LICENSE).

[Add to a project](Docs/GettingStarted.md) · [Agent and Python tools](Docs/Automation.md) · [Performance and limits](Docs/Model.md) · [Pinewater Valley](https://github.com/OpenLevelKit/Showcase)

![TrailLab shows a busy upper route and a faint lower route around the same boulder.](Docs/Images/TrailLab.webp)

## Play TrailLab

[Draw on a blank meadow](https://openlevelkit.dev/play/traillab/) in a WebGPU browser. Drag between A and B and wait a few seconds to see grass grow back. You can also [compare the fork](https://openlevelkit.dev/play/traillab/?scene=fork), [watch recovery](https://openlevelkit.dev/play/traillab/?scene=recovery) or [host the download](Docs/Web.md).

### Run the source project

Use Unreal Engine 5.9 with a compatible C++ toolchain. In Windows PowerShell, set `UE_59_ROOT` to the folder containing `Engine` if automatic discovery fails.

```powershell
git clone https://github.com/OpenLevelKit/OpenFootpaths.git
cd OpenFootpaths
$UE = & ./Tools/engine.ps1
$Project = (Resolve-Path ./TrailLab.uproject).Path
& "$UE/Engine/Build/BatchFiles/Build.bat" TrailLabEditor Win64 Development "-Project=$Project" -WaitMutex
& "$UE/Engine/Binaries/Win64/UnrealEditor.exe" $Project
```

Press **Play** on the Crossing map. The upper fork starts with twenty walks and the lower fork with five. Press **Space** to see the preferred route. Save a snapshot with **S**, press **G** several times, then **2** repeatedly and **Space** if the preview is off. Restore with **L**.

| Input | Result |
| --- | --- |
| Left drag | Draw a grounded track between the A and B markers or anywhere on the field. |
| 1 / 2 | Add five walks to the upper or lower fork. |
| W | Cycle through three brush widths. |
| R | Toggle recovery after drawing. Wear halves every five seconds when enabled. |
| G | Advance one recovery half-life. |
| Z | Undo the last edit. |
| Space | Show or hide the supported route and its knots. |
| S / L | Save or load the field in memory for this run. |
| C / H | Clear both routes or hide the controls. |

| Upper route | Regrowth | Lower route |
| --- | --- | --- |
| ![The preview follows the upper trail.](Docs/Images/North.webp) | ![Grass returns after six half-lives.](Docs/Images/Regrown.webp) | ![The lower route wins after thirty new walks.](Docs/Images/South.webp) |

Choose **Tools → Capture walked path** during Play. Stop Play, then select **Tools → Preview captured path** and **Tools → Keep path as editable spline**. The editor adds a tagged actor in one undoable transaction. Save the level when ready. [Detailed instructions and PCG setup](Docs/GettingStarted.md#keep-a-spline-for-pcg).

## What ships

- [Runtime](Plugins/OpenFootpaths/Source/OpenFootpaths/Public) with a distance-based field, a walker component, Blueprint nodes, sparse snapshots, a shared material function and on-demand route extraction.
- [Editor tools](Docs/Automation.md) with twelve Unreal MCP calls, Python support, a [machine-readable index](Docs/mcp-tools.json) and an [agent skill](.agents/skills/openfootpaths/SKILL.md). No external service is required to play.
- [TrailLab](Source/TrailLab) with an actual Landscape, original procedural grass and a fork around an excluded boulder. The [unmarked view](Docs/Images/Fork.webp) is from the sample.

This is experimental source for UE 5.9. Each field covers one fixed XY area and one ground height per cell. You supply ground contacts and exclusions. Route selection favors well-worn corridors and can combine segments of different walks. It does not validate arbitrary collision, replicate trails or change navigation. [Read the model and limits](Docs/Model.md).

## Verification

The portable tests compile the same grid and route code used by Unreal. GitHub Actions covers MSVC and Linux GCC/Clang with address and undefined-behavior sanitizers. Engine checks need a local licensed installation. Use Python 3.10+ and Pillow for the capture checks. Use a clean, separate checkout for editor tests.

```powershell
./Tools/test.ps1
python Tools/tool_index.py
python -m unittest discover -s Tests
node --test Tests/launcher.test.mjs
./Tests/verification.ps1
./Tools/test_engine.ps1
./Tools/test_mcp.ps1
./Tools/test_pcg.ps1
./Tools/capture.ps1
```

The engine test builds the host and tests Unreal with D3D12 validation. The MCP test opens an isolated editor, verifies its loopback session, runs Play and Stop, and discards that child’s changes on exit. The PCG test samples the kept route in a separate unsaved session. The capture script checks six 1080p game frames. Keep logs and unreviewed captures local.

[The asset generator](Tools/build_sample.py) documents the material graphs and Landscape. Run it only in a disposable editor checkout with the editor's `-ExecutePythonScript` option. It rewrites the sample materials and creates the map and function if absent. Normal builds use the checked-in assets.

Contributions from developers and their agents are welcome. Include a small reproducer and follow [the contributor instructions](AGENTS.md).
