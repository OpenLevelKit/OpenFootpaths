# Turn footsteps into dirt paths in Unreal Engine 5.9

Start in [TrailLab](../README.md#play-traillab), then bring the same field to your own ground material. OpenFootpaths is free for hobby and commercial work under MIT. It supports a local game or a designer’s Play In Editor session.

## Add the plugin

1. Copy only `Plugins/OpenFootpaths` from a clean source checkout into the same location in a C++ project. Leave out Binaries, Intermediate and Saved. Enable **OpenFootpaths** in the project, regenerate project files if needed and build the editor target.
2. For C++, add `OpenFootpaths` to the host module's dependencies. Use a public dependency if your public headers expose its types. The runtime needs Engine and Landscape. Only editor targets need the 5.9 Toolset Registry. The TrailLab host also enables Procedural Mesh Component for its grass and boulders.
3. Place an **Open Footpath Field** at the center of one surface. With default settings it covers 25.6 × 25.6 metres. Keep it upright at unit scale and avoid moving it during play. Set **Initial Settings** before Play. Put the two route widgets on the expected endpoints of a walk.

## Connect the ground and vegetation

In the Content Browser enable **Show Plugin Content**. Add `/OpenFootpaths/Materials/MF_FootpathWear` to a ground material. Its output ranges from 0 to 1. Feed it to the alpha of a Lerp between grass and soil. Adjust roughness, normals and color independently. Wear is zero outside the field.

- **Landscape.** Enable **Use Dynamic Material Instance** on the Landscape before Play. On or after the field's BeginPlay, call **Bind Landscape** on the field with that proxy. Repeat for each loaded proxy on the surface. The sample's `Crossing` level and `M_Meadow` show this setup. The WebGPU sample binds the same material to a flat mesh on the mobile renderer. When using [OpenGrass](https://github.com/OpenLevelKit/OpenGrass), call **Bind Material** for both grass materials after planting so paths persist as blades switch to cards.
- **Static or procedural mesh.** Create a dynamic instance on the ground material slot. Pass that instance to **Bind Material** on the field. Use the same binding for each affected grass material. Each instance represents one field. A successful bind supplies parameters. A material that ignores the parameters has no visual effect.
- **Grass.** In TrailLab’s `M_Sprouts`, UV0.x stores each vertex's height above the root in centimetres. World Position Offset lowers the blade by that height as wear grows. Adapt this to your mesh's pivot and height data. Check bounds and shadows. Collision, grass spawning, navigation and unrelated foliage materials stay unchanged.

Bind after **Configure** if you set up the grid explicitly. The field owns `FootpathMask`, a bilinear linear-space G8 texture. `FootpathBounds` is a vector with minimum X, minimum Y, inverse width and inverse height in centimetres. Existing live bindings refresh after a resize or restore. The material function samples the undisplaced world position at mip zero so both pixel and vertex stages can use it.

## Record traffic

For an Unreal Character, attach **Footpath Walker Component** and assign its **Field**. In Blueprint you can set this reference from a spawner when it has both actors. Default sampling follows the capsule bottom after movement. Walking through the center of a cell adds about one trip. **Full Wear Trips** defaults to 16.

For a custom pawn disable **Follow Character**. Call **Submit Contact** with your ground point and grounded state. Report a missing contact on a jump, or call **Break Trail** on teleport or after resetting a field. Movement over **Max Step Cm** (default 200) starts a new track. Stationary contacts add nothing.

For scripted traffic call **Record Segment** or **Record Walk** directly. Split disconnected walks yourself. Here is a minimal C++ rehearsal on flat ground. Positions are world centimetres.

```cpp
#include "OpenFootpathField.h"

void Rehearse(AOpenFootpathField& Field)
{
    const FVector C = Field.GetFieldCenter();
    const FVector A = C + FVector(-800, 0, 0);
    const FVector B = C + FVector(800, 0, 0);
    Field.ExcludeDisk(C, 155);
    Field.RecordWalk({A, C + FVector(0, 315, 0), B}, 60, 16);
    Field.RecordWalk({A, C - FVector(0, 315, 0), B}, 60, 3);
    const TArray<FVector> Knots = Field.FindRoute(A, B, 1);
    // Check for at least two knots, then draw or inspect the line.
}
```

Use **Exclude Disk** before recording. It clears cells whose centers land inside the disk and keeps them blocked until you release them. Include a margin for the body radius, path width and the cell diagonal. This controls route support. It cannot prevent a pawn from moving through collision.

## Save and regrow

On a SaveGame Blueprint add a **Footpath Snapshot** variable, mark it SaveGame, assign **Make Snapshot** and use Unreal's Save Game to Slot. At load, pass that variable to **Restore Snapshot** and check the result. A restore includes the saved world anchor, settings, wear, mean ground heights and excluded cells. It leaves a field intact if validation fails. Store the containing level identifier alongside it in your game and restore only into the matching surface. Snapshots omit identities, input events and movement timelines. The pattern of visited places can still reveal behavior. Treat saves as local game data.

Automatic regrowth runs once per second of game time and has a five-minute half-life by default. Disable it before BeginPlay to supply a custom clock. For elapsed offline time call **Regrow** once after loading. TrailLab uses a separate demonstration clock. Fork starts paused. In the [browser meadow](https://openlevelkit.dev/play/traillab/), wear halves every five seconds after a 1.5 second rest. Press R to toggle that clock or G to advance a half-life. An editor capture is separate from a SaveGame.

## Keep a spline for PCG

1. Walk the route several times in Play In Editor. In TrailLab press **Space** to preview. Press **Shift+F1** to free the pointer if needed.
2. While still playing, select **Tools → Capture walked path**. When several fields exist, select the intended one in the active world. Check the cyan line. A gap, blocked corner or unworn endpoint prevents a route.
3. Stop Play. In the same level choose **Tools → Preview captured path**. For another destination on the captured field, use [RefineFootpath](Automation.md#tools). No live walker is required.
4. Choose **Tools → Keep path as editable spline**. Inspect the new **Walked Path** actor. Undo removes it. Save the level yourself when it looks right. **Discard captured path** releases a pending review.
5. In an editor PCG graph use **Get Spline Data** with the actor filter set to all world actors and selection by the `OpenFootpaths` tag. Limit the graph to the desired area. Connect a **Spline Sampler** to place points along the route. To keep trees clear, use **Find Closest Point On Spline**. Compare each candidate’s distance from that position against half the desired path width plus the planting margin. Test endpoints and the inner bend.

The kept actor has an ordinary editable Unreal `USplineComponent`. Linear segments keep the line within the sampled corridor. Adjusting points, switching to curved interpolation or generating a wide road needs another clearance check. The spline survives regrowth and does not repaint the live mask by itself. [The PCG test](../Tools/test_pcg.py) checks conversion, length, segment count and clearance. The sample ships without a planting graph.
