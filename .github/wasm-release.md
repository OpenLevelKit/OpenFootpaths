**[Draw a trail in TrailLab](https://openlevelkit.dev/play/traillab/)** in a desktop browser with WebGPU, hardware acceleration and BC texture compression. This is the Unreal Engine 5.9 sample for [OpenFootpaths](https://openlevelkit.dev/plugins/openfootpaths/), a free MIT plugin. Allow about 82 MB for Forward or 86 MB for Deferred on first play, plus the launcher.

This build keeps both endpoints visible when you resize the game or use a narrower window. Drag from A to B around the rocks and press **Space** to see the route. Draw over your path to deepen it. After a short rest the wear halves every five seconds. Press **R** to pause or resume growth, **W** for a different brush width or **G** to halve wear immediately.

[Compare a busy fork](https://openlevelkit.dev/play/traillab/?scene=fork) or [watch a track recover](https://openlevelkit.dev/play/traillab/?scene=recovery). Use **1** and **2** to send five more walkers along either branch. **S** and **L** store and restore one meadow for this session. **Z** undoes one edit, **C** clears the meadow and **H** hides the controls.

To play the experimental WebGPU build locally, verify the ZIP against the adjacent SHA-256 file, read `TrailLab-Terms.txt` and follow the [serving guide](https://github.com/OpenLevelKit/OpenFootpaths/blob/v0.1.0-wasm.2/Docs/Web.md). Keep the compiled Unreal runtime and notices together.
