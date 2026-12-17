# How OpenFootpaths measures traffic

## Distance and timing

The field stores one single-precision trip count and one mean height per XY cell. A negative trip count marks an excluded cell. A continuous walk adds the line integral of a compact kernel. With distance r, radius R and distance s along the walk, the weight is

```text
3 / (4 R) × max(0, 1 - (r / R)²)
```

Here r is the distance from the cell center to the **moving** contact. Internally the squared distance separates into perpendicular distance squared and the squared offset along the segment. Integrating over the clipped interval gives one trip for a full centered crossing. The first moment of that same interval supplies the height on a slope. Splitting an identical line at frame boundaries preserves the integral up to floating-point accumulation. Different sampled curves, jumps and changing recovery schedules can still produce different paths.

Short movements visit a small rectangle. Long diagonals also clip each row to the brush width. Recovery multiplies a common scale by `2^(-seconds / halfLife)`. Occasionally the field folds the scale into its active bounds to keep precision. The CPU accumulates unsaturated display detail up to 65,535 equivalent trips. The visual mask uses rounded, saturated 8-bit linear wear.

## Limits

| Input | Supported range |
| --- | --- |
| Resolution | 8–1024 cells per side, rectangular |
| Cell size | 1–10,000 cm |
| Brush radius | 1–64 cells |
| Walk | 2–256 points, all inside the field |
| Passes | Positive, up to 1,024 per segment |
| Full wear | 0.01–65,535 trips |
| Half-life | At least 0.01 seconds |
| Disk | Positive radius up to 1,024 cells |
| Editor review | One capture, up to 4,096 linear knots |

The minimum XY edge belongs to the grid and the maximum edge is outside it. Heights are stored relative to the fixed center. A field represents one elevation per XY cell. Use separate fields and material instances for overlapping floors or bridges. Floating-point material parameters can lose precision far from the world origin. There is no automatic world rebasing, tiled streaming, multiplayer synchronization, navigation bake or physical terrain deformation.

## Route selection

A* searches eight neighbors with edge length multiplied by `1 + 24 / (1 + min(tripsA, tripsB))`. The current peak bounds the remaining cost. Cells below the requested threshold are impassable. Diagonal movement also needs both adjoining axial cells. A widely used path therefore has an advantage, but distance still matters. This is a connected, traffic-weighted route. A network of crossings can yield a route no individual took.

The simplifier fits up to 64 steps at a time. It checks the 3D deviation against 0.75 of a cell and tests every touched XY cell, including corners. The returned knots use cell centers and measured heights. Validate the resulting path against your actual geometry and clearance. Route extraction and snapshots are synchronous. Request them after a walk or for an explicit preview.

## Cost and verification

A 512 × 512 field uses 2 MiB of grid payload and a 256 KiB G8 mask before resource overhead, CPU staging, snapshots or search scratch. A field with no bound material or mask request does no GPU uploads. Changes coalesce into one dirty bounding rectangle for the next game tick. Distant contacts or regrowth can cover most of the field. `FlushMask` reports submitted source bytes before driver alignment. There is no GPU readback in normal use.

On one Windows MSVC optimized run, the median of five 512 × 512 trials was about 0.67 microseconds per two-cell segment at radius three, 0.28 ms for full mask generation, 0.065 ms per long diagonal and 0.61 ms for a 482-cell route. Reproduce with [the portable benchmark](../Tests/model.cpp). These CPU numbers exclude rendering, transfers and game logic. Profile your own target to set a frame budget. The D3D12 automation test separately verifies a 48-byte update for an 8 × 6 dirty area and zero on an idle flush.

The portable suite compares the same walk at 30, 60 and 120 Hz. It also checks 100 sloped and reverse walks, blocked diagonals, competing forks, saturation after decay and malformed saves. The Unreal suite covers local contacts, tagged SaveGame serialization, partial texture updates, spline creation, Undo and Redo. TrailLab and Pinewater supply separate image checks.
