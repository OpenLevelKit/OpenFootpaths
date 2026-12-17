"""Check Python calls and PCG's actual spline conversion in a disposable editor."""
import math

import unreal as ue

if "-FootpathTestSession" not in ue.SystemLibrary.get_command_line().split():
    raise RuntimeError("Use Tools/test_pcg.ps1 in an isolated test session")


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def point(x, y):
    return ue.Vector(520 + x, -310 + y, 15)


tools = ue.OpenFootpathsToolset
field = tools.create_footpath_field(point(0, 0))
require(field.id and not field.error, "Field creation")
a, b = point(-800, 0), point(800, 0)
tools.exclude_footpath_disk(field.id, point(0, 0), 155)
for y, passes in [(315, 16), (-315, 3)]:
    result = tools.replay_footpath(field.id, [a, point(0, y), b], 60, passes)
    require(not result.error, "Route replay")
captured = tools.capture_footpath(field.id, a, b, 1)
require(captured.capture_id and len(captured.points) >= 3, "Review")
kept = tools.keep_footpath(captured.capture_id)
require(kept.spline_actor and not kept.error, "Keep reviewed route")

actors = ue.get_editor_subsystem(ue.EditorActorSubsystem).get_all_level_actors()
actor = next(actor for actor in actors if actor.get_name() == kept.spline_actor)
require(actor.actor_has_tag("OpenFootpaths"), "Actor tag")
spline = actor.get_component_by_class(ue.SplineComponent)
data = ue.PCGSplineData()
data.initialize(spline)
require(data.get_num_segments() == len(kept.points) - 1, "PCG segment count")
require(abs(data.get_length() - spline.get_spline_length()) < .05, "PCG length")
tested = 0
for i in range(data.get_num_segments()):
    length = data.get_segment_length(i)
    count = math.ceil(length / 3)
    for j in range(count + 1):
        p = data.get_location_at_distance(i, j * length / count, True)
        offset = p - point(0, 0)
        require(math.hypot(offset.x, offset.y) > 155, "PCG point hit the boulder")
        if abs(offset.x) < 100:
            require(offset.y > 180, "Selected the wrong fork")
        tested += 1
ue.log(f"TRAIL_PCG_PASSED {tested} PCG samples covered the kept spline")
