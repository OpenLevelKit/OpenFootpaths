"""Build original TrailLab assets in a disposable 5.9 editor. No texture imports."""

import unreal as u

assets = u.EditorAssetLibrary
edit = u.MaterialEditingLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
props = u.MaterialProperty
game = "/Game/TrailLab"
plugin = "/OpenFootpaths/Materials"


def create(folder, name, kind, factory):
    if not assets.does_directory_exist(folder):
        assets.make_directory(folder)
    path = folder + "/" + name
    if assets.does_asset_exist(path):
        return assets.load_asset(path)
    return tools.create_asset(name, folder, kind, factory())


def node(graph, kind, x=0, y=0, **settings):
    method = (edit.create_material_expression_in_function if isinstance(graph, u.MaterialFunction)
              else edit.create_material_expression)
    result = method(graph, getattr(u, "MaterialExpression" + kind), x, y)
    if settings:
        result.set_editor_properties(settings)
    return result


def connect(source, target, pin="", output=""):
    if not edit.connect_material_expressions(source, output, target, pin):
        raise RuntimeError(f"Connection failed at {pin}")


def code(graph, title, body, size, **inputs):
    declarations = []
    for name in inputs:
        item = u.CustomInput()
        item.set_editor_property("input_name", name)
        declarations.append(item)
    output = getattr(u.CustomMaterialOutputType, "CMOT_FLOAT" + str(size))
    result = node(graph, "Custom", -390, 0, description=title, inputs=declarations, code=body, output_type=output)
    for name, source in inputs.items():
        connect(source, result, name)
    return result


def world(graph):
    return node(graph, "WorldPosition", -1050, -260,
                world_position_shader_offset=u.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)


def save(asset):
    if not assets.save_loaded_asset(asset, False):
        raise RuntimeError("Could not save " + asset.get_name())
    u.log("TRAIL_ASSET " + asset.get_name())


def mask_function():
    name = "MF_FootpathWear"
    if assets.does_asset_exist(plugin + "/" + name):
        # Keep the stable output ID referenced by other materials.
        return assets.load_asset(plugin + "/" + name)
    graph = create(plugin, name, u.MaterialFunction, u.MaterialFunctionFactoryNew)
    graph.set_editor_properties(dict(expose_to_library=True,
        description="Linear OpenFootpaths wear in world XY. Bind the field to the material instance or Landscape."))
    bounds = node(graph, "VectorParameter", -1050, 0, parameter_name="FootpathBounds",
                  default_value=u.LinearColor(0, 0, 0, 0))
    full = node(graph, "AppendVector", -700, 0)
    connect(bounds, full, "A")
    connect(bounds, full, "B", "A")
    mask = node(graph, "TextureObjectParameter", -820, 330, parameter_name="FootpathMask",
                texture=assets.load_asset("/Engine/EngineResources/WhiteSquareTexture"),
                sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
    wear = code(graph, "Sample only this field", """
float2 uv = (P.xy - Bounds.xy) * Bounds.zw;
float active = step(1e-12, min(Bounds.z, Bounds.w));
float2 inside = step(0.0, uv) * (1.0 - step(1.0, uv));
return active * inside.x * inside.y * Texture2DSampleLevel(Trail, TrailSampler, saturate(uv), 0).r;
""", 1, P=world(graph), Bounds=full, Trail=mask)
    connect(wear, node(graph, "FunctionOutput", 0, 0, output_name="Wear"))
    edit.update_material_function(graph)
    save(graph)
    return graph


def material(name, **settings):
    graph = create(game, name, u.Material, u.MaterialFactoryNew)
    edit.delete_all_material_expressions(graph)
    if settings:
        graph.set_editor_properties(settings)
    return graph


def finish(graph, outputs):
    for prop, expr in outputs.items():
        if not edit.connect_material_property(expr, "", prop):
            raise RuntimeError("Invalid property " + str(prop))
    edit.layout_material_expressions(graph)
    edit.recompile_material(graph)
    save(graph)


noise = """
struct TrailNoise {
    float Seed(float2 cell) {
        float3 h = frac(cell.xyx * float3(.1731, .1137, .1521));
        h += dot(h, h.yzx + 33.33);
        return frac((h.x + h.y) * h.z);
    }
    float Value(float2 xy) {
        float2 m = floor(xy), f = frac(xy);
        f = f * f * (3.0 - 2.0 * f);
        return lerp(lerp(Seed(m), Seed(m+float2(1,0)), f.x),
                    lerp(Seed(m+float2(0,1)), Seed(m+1), f.x), f.y);
    }
} n;
"""


def meadow(function):
    graph = material("M_Meadow")
    lookup = edit.create_material_function_call(graph, function, -650, 0)
    color = code(graph, "Meadow and trodden earth", noise + """
float2 pos = P.xy;
float grain = n.Seed(floor(pos / 1.65));
float fleck = n.Value(pos * .17);
float2 q = float2(.81*pos.x + .58*pos.y, .81*pos.y - .58*pos.x);
float2 warp = float2(n.Value(pos * .018), n.Value(q * .022)) * 1.3;
float soil = .57 * n.Value(.019*q + warp) + .43 * n.Value(pos * .051);
float cloud = .64 * n.Value(pos * .005) + .36 * soil;
float edge = .33 * grain + .44 * fleck + .23 * soil - .5;
float3 grass = lerp(float3(.017,.056,.031), float3(.124,.211,.036), cloud);
float3 dirt = lerp(float3(.158,.064,.025), float3(.44,.278,.138), .72*soil+.28*cloud);
float path = smoothstep(.065, .71, Wear + edge * .72 * saturate(Wear * 6.0));
float stones = smoothstep(.88, .96, fleck) * path;
float3 shade = lerp(grass, dirt, path) * (.64 + .45 * grain + .21 * fleck);
return lerp(shade, (.27 + .26*grain) * float3(1,.87,.67), stones);
""", 3, P=world(graph), Wear=lookup)
    finish(graph, {props.MP_BASE_COLOR: color, props.MP_ROUGHNESS: node(graph, "Constant", r=.94)})


def grass(function):
    graph = material("M_Sprouts", two_sided=True)
    lookup = edit.create_material_function_call(graph, function, -650, 0)
    bend = code(graph, "Settle blades under traffic", """
float k = smoothstep(0.04, 0.65, Wear);
return float3(3.0 * k * Blade.y, 0, -k * (Blade.x + 1.5));
""", 3, Wear=lookup, Blade=node(graph, "TextureCoordinate"))
    normal = code(graph, "Light both faces", "return float3(0,0,Facing);", 3, Facing=node(graph, "TwoSidedSign"))
    finish(graph, {props.MP_BASE_COLOR: node(graph, "VertexColor"), props.MP_WORLD_POSITION_OFFSET: bend,
                   props.MP_NORMAL: normal,
                   props.MP_ROUGHNESS: node(graph, "Constant", r=.88)})


def pigment():
    graph = material("M_Pigment")
    color = code(graph, "Weathered stone", noise + """
float2 pos = P.xy + P.z * float2(.65, -.43);
float grain = n.Seed(floor(pos * 1.2));
float tint = n.Value(pos * .06);
float ridge = abs(frac(.015*P.y-.005*P.x+.01*P.z + .12*tint) - .5);
float band = 1 - smoothstep(.002,.021,ridge);
float moss = smoothstep(.61, .78, tint * .68 + grain * .12 + .2 * n.Value(pos * .014));
float3 rock = Tint * (.6 + .32 * grain + .41 * tint + .24 * band);
return lerp(rock, float3(.133,.16,.045), moss) * lerp(.44, 1.0, saturate(P.z / 22.0));
""", 3, P=world(graph), Tint=node(graph, "VertexColor"))
    finish(graph, {props.MP_BASE_COLOR: color, props.MP_ROUGHNESS: node(graph, "Constant", r=.86)})


def level():
    path = game + "/Crossing"
    if assets.does_asset_exist(path):
        return
    editor = u.get_editor_subsystem(u.LevelEditorSubsystem)
    if not editor.new_level(path):
        raise RuntimeError("Could not create Crossing")
    terrain = u.get_editor_subsystem(u.LandscapeEditorSubsystem)
    landscape = terrain.create_landscape(u.Vector(0, 0, 0), u.Rotator(0, 0, 0), u.Vector(32, 32, 32),
                                         u.IntPoint(2, 2), 1, 63, assets.load_asset(game + "/M_Meadow"))
    landscape.set_editor_property("use_dynamic_material_instance", True)
    landscape.set_actor_label("Crossing meadow")
    if not editor.save_current_level():
        raise RuntimeError("Could not save Crossing")


wear = mask_function()
meadow(wear)
grass(wear)
pigment()
level()
u.log("TRAIL_SAMPLE_READY")
