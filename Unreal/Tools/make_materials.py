"""Makes the project's materials. Run inside Unreal by in-engine.sh, or from the editor's Python console.

M_Paint   everything solid: a colour with grain, which rain darkens and snow covers
M_Cloth   the same, seen from both sides
M_Land    the same, with a colour for each corner of the ground and snow that never melts
M_Folk    skin, cloth and fur: a colour for each person or beast, times the colours sculpted into the shape
M_Leaf    whatever grows: the same for leaves, which let light through and give way to the wind. Wood keeps its own colour
M_Flame   a tongue of fire
M_Smoke   a puff of smoke
M_Moon    the moons, lit by the sun wherever it is
M_Thread  a thread of Mana: a bright line, with black edges if the magic is dark
M_Drop    falling rain and snow, slightly see-through
"""
import unreal

NOISE = """
struct FGrain {
  float h(float3 p) { p = frac(p * 0.1031); p += dot(p, p.zyx + 31.32); return frac((p.x + p.y) * p.z); }
  float n(float3 p) {
    float3 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f);
    return lerp(lerp(lerp(h(i), h(i + float3(1,0,0)), f.x), lerp(h(i + float3(0,1,0)), h(i + float3(1,1,0)), f.x), f.y),
                lerp(lerp(h(i + float3(0,0,1)), h(i + float3(1,0,1)), f.x), lerp(h(i + float3(0,1,1)), h(i + float3(1,1,1)), f.x), f.y), f.z);
  }
  // Turned off the axes, so that the grid behind the noise does not show on walls.
  float3 turn(float3 p) { return float3(dot(p, float3(0.8, 0.36, 0.48)), dot(p, float3(-0.6, 0.48, 0.64)), dot(p, float3(0, -0.8, 0.6))); }
  float3 back(float3 q) { return q.x * float3(0.8, 0.36, 0.48) + q.y * float3(-0.6, 0.48, 0.64) + q.z * float3(0, -0.8, 0.6); }
  float f(float3 p) { p = turn(p); return n(p) * 0.5 + n(p * 2.03) * 0.3 + n(p * 4.1) * 0.2; }
  float snow(float3 nrm, float g, float amount) { return smoothstep(0.12, 0.5, nrm.z + (g - 0.5) * 0.35) * saturate(amount * 1.6 - (1 - g) * 0.6 * (1 - amount)); }
  float puddle(float3 p, float3 nrm, float wet) { return smoothstep(0.93, 0.99, nrm.z) * smoothstep(0.74 - 0.19 * wet, 0.8 - 0.19 * wet, n(p / 190) * 0.8 + n(p / 45) * 0.2) * saturate(wet * 2); }
} z;
"""
PAINT = NOISE + """
float g = z.f(Pos / 28), big = z.n(Pos / 410);
float3 c = Tint * lerp(1.0, 0.7 + 0.6 * (0.6 * g + 0.4 * big), Grain);
// Broad brush strokes: warm where the light would fall and cool in between.
float3 b = Pos / 95 + 1.4 * float3(z.n(Pos / 230), z.n(Pos / 230 + 17), z.n(Pos / 230 + 41));
float stroke = smoothstep(0.36, 0.64, z.n(b * float3(1, 1, 1.6)) * 0.65 + z.n(b * 2.3 + 9) * 0.35);
c *= lerp(float3(1, 1, 1), lerp(float3(0.84, 0.92, 1.05), float3(1.14, 1.06, 0.9), stroke), saturate(Grain));
c *= 1 - 0.45 * Wet * smoothstep(0.1, 0.7, Nrm.z) - 0.12 * Wet;
// Nothing throws back nearly all the light that falls on it, or light between walls and leaves would grow with every bounce.
c = min(c, CAP);
return lerp(c, float3(0.78, 0.81, 0.86), z.snow(Nrm, g, Snow));
"""
ROUGH = NOISE + """
float r = lerp(Rough, 0.42, Wet * smoothstep(0.1, 0.7, Nrm.z));
r = lerp(r, 0.06, z.puddle(Pos, Nrm, Wet));
return lerp(r, 0.8, z.snow(Nrm, z.f(Pos / 28), Snow));
"""
NORMAL = NOISE + """
float level = 1 - z.puddle(Pos, Nrm, Wet);
float3 q = z.turn(Pos) / 7; float a = z.n(q);
float3 d = float3(z.n(q + float3(0.3,0,0)) - a, z.n(q + float3(0,0.3,0)) - a, z.n(q + float3(0,0,0.3)) - a);
d = z.back(d) * Grain * 0.28 * level;
float2 w = Pos.xy / 100;
d.xy += Ripple * float2(cos(w.x * 2.1 + w.y * 0.9 + Tim * 1.3) + 0.6 * cos(w.x * 5.3 - w.y * 2.2 + Tim * 2.1), cos(w.y * 2.4 - w.x * 0.7 + Tim * 1.1) + 0.6 * cos(w.y * 4.9 + w.x * 1.7 + Tim * 2.4));
return normalize(Nrm - (d - Nrm * dot(d, Nrm)));
"""
# Trees and grass stand on their own origins, so height above those says how far up a point is.
SWAY = """
float up = max(Pos.z - Foot.z, 0) / 1000, phase = dot(Foot.xy, float2(0.0021, 0.0017)) + dot(Pos.xy - Foot.xy, float2(0.0021, 0.0017));
float s = 0.6 + 0.4 * sin(Tim * 1.7 + phase) + 0.15 * sin(Tim * 4.3 + phase * 3.1);
return float3(Wnd.xy * (Sway * up * up * s), 0);
"""

# Fire and smoke are drawn on upright cards that face the viewer. Moving noise eats into a simple shape on each card.
CARD = NOISE + """
float rising = dot(float2(ddx(Uv.y), ddy(Uv.y)), float2(ddx(Pos.z), ddy(Pos.z)));
float across = Uv.x * 2 - 1, up = rising > 0 ? Uv.y : 1 - Uv.y;
"""
FLAME = CARD + """
float lick = z.f(float3(Pos.xy / 42, (Pos.z - 300 * Tim) / 75));
float curl = z.n(float3(Pos.xy / 90, (Pos.z - 190 * Tim) / 120)) - 0.5;
float edge = abs(across + curl * up * 1.3) / (0.2 + 0.75 * sqrt(saturate(1 - up)));
float body = 1 - edge - up * 0.75 + (lick - 0.42) * 2.1 * (0.25 + up);
float shape = smoothstep(0.0, 0.45, body) * smoothstep(0.0, 0.12, up) * smoothstep(1.0, 0.8, up) * smoothstep(1.0, 0.75, abs(across));
return lerp(Tint, float3(1.0, 0.62, 0.2), smoothstep(0.35, 1.0, body)) * shape * Strength;
"""
SMOKE = CARD + """
float rim = length(float2(across, up * 2 - 1));
float churn = z.f(float3(Pos.xy / 130, (Pos.z - 110 * Tim) / 130));
return smoothstep(1.0, 0.2, rim + (churn - 0.45) * 1.1) * smoothstep(1.0, 0.8, rim) * Strength;
"""

MOON = """
float lit = lerp(smoothstep(-0.08, 0.5, dot(normalize(Nrm), Sun)), 0.8, Flat);
return pow(max(Corner, 0.0001), 2.2) * 8 * (lit + 0.015) * Strength;
"""

# Uv.x runs across the ribbon, and Uv.y says how dark the magic is.
THREAD = """
float m = abs(Uv.x * 2 - 1);
return Corner.rgb * (exp(-m * m * lerp(7, 22, Uv.y)) * Fade * Strength);
"""
THREAD_EDGE = """
float m = abs(Uv.x * 2 - 1);
return Uv.y * Fade * 0.95 * (1 - m * m * m * m);
"""

lib = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
FLOAT1, FLOAT3 = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3


def make(name, two_sided=False, see_through=False, land=False, folk=False, leaf=False):
    path = "/Game/Horizon/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    m = tools.create_asset(name, "/Game/Horizon", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("two_sided", two_sided)
    m.set_editor_property("tangent_space_normal", False)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    if see_through:
        m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
        m.set_editor_property("enable_responsive_aa", True)  # or fast drops leave trails of dots
    if leaf:
        m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    row = [0]

    def node(kind, **values):
        row[0] += 1
        e = lib.create_material_expression(m, kind, -900, row[0] * 120)
        for key, value in values.items():
            e.set_editor_property(key, value)
        return e

    def scalar(called, value):
        return node(unreal.MaterialExpressionScalarParameter, parameter_name=called, default_value=value)

    def vector(called, r, g, b):
        return node(unreal.MaterialExpressionVectorParameter, parameter_name=called, default_value=unreal.LinearColor(r, g, b, 1))

    source = {
        "Pos": node(unreal.MaterialExpressionWorldPosition), "Nrm": node(unreal.MaterialExpressionVertexNormalWS),
        "Tim": node(unreal.MaterialExpressionTime), "Tint": vector("Color", 0.5, 0.5, 0.5), "Wnd": vector("Wind", 0, 0, 0),
        "Grain": scalar("Grain", 0.0), "Rough": scalar("Rough", 0.85), "Wet": scalar("Wet", 0.0), "Snow": scalar("Snow", 0.0),
        "Ripple": scalar("Ripple", 0.0), "Sway": scalar("Sway", 0.0),
        "Foot": node(unreal.MaterialExpressionTransformPosition, transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_INSTANCE,
                     transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD),
    }
    assert lib.connect_material_expressions(node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(0, 0, 0, 0)), "", source["Foot"], "")
    outputs = {}
    if land:
        # The corners' colours are stored as square roots, to keep dark ones smooth.
        source["Corner"] = node(unreal.MaterialExpressionVertexColor)
        source["White"], outputs["White"] = source["Corner"], "A"

    if folk or leaf:
        # Shapes hold their colours at an eighth of their strength, so that some can be brighter than the dye.
        source["Corner"] = node(unreal.MaterialExpressionVertexColor)
        source["Dye"] = node(unreal.MaterialExpressionPerInstanceCustomData3Vector, data_index=0, const_default_value=unreal.LinearColor(1, 1, 1, 1))

    if leaf:
        source["Leaf"], outputs["Leaf"] = source["Corner"], "A"

    def write(code, gives, target, *names):
        inputs = []
        for n in names:
            i = unreal.CustomInput()
            i.set_editor_property("input_name", n)
            inputs.append(i)
        e = lib.create_material_expression(m, unreal.MaterialExpressionCustom, -400, 200 * len(names))
        e.set_editor_property("inputs", inputs)
        e.set_editor_property("output_type", gives)
        e.set_editor_property("code", code)
        for n in names:
            assert lib.connect_material_expressions(source[n], outputs.get(n, ""), e, n), "%s: could not connect %s" % (name, n)
        assert lib.connect_material_property(e, "", target), "%s: could not connect %s" % (name, target)

    P = unreal.MaterialProperty
    COLOUR = PAINT.replace("CAP", "lerp(0.8, 0.5, Leaf)" if leaf else "0.8")
    if land:
        write(COLOUR.replace("Tint", "Corner * Corner").replace("Snow)", "max(Snow, White))"), FLOAT3, P.MP_BASE_COLOR, "Pos", "Nrm", "Corner", "White", "Grain", "Wet", "Snow")
        write(ROUGH.replace("Snow)", "max(Snow, White))"), FLOAT1, P.MP_ROUGHNESS, "Pos", "Nrm", "Rough", "White", "Wet", "Snow")
    elif leaf:
        # A leaf throws back some light and lets some through. Together that has to stay well below all of it, or light between leaves grows with every bounce.
        paint = "min(lerp(1, Dye, Leaf) * pow(max(Corner, 0.0001), 2.2) * 8, lerp(0.9, 0.5, Leaf))"
        write(COLOUR.replace("Tint", paint), FLOAT3, P.MP_BASE_COLOR, "Pos", "Nrm", "Corner", "Dye", "Leaf", "Grain", "Wet", "Snow")
        write(ROUGH, FLOAT1, P.MP_ROUGHNESS, "Pos", "Nrm", "Rough", "Wet", "Snow")
        write("return %s * float3(1.1, 1.0, 0.6) * Leaf * 0.24 * (1 - Snow);" % paint, FLOAT3, P.MP_SUBSURFACE_COLOR, "Corner", "Dye", "Leaf", "Snow")
    elif folk:
        write(COLOUR.replace("Tint", "min(Dye * pow(max(Corner, 0.0001), 2.2) * 8, 0.9)"), FLOAT3, P.MP_BASE_COLOR, "Pos", "Nrm", "Corner", "Dye", "Grain", "Wet", "Snow")
        write(ROUGH, FLOAT1, P.MP_ROUGHNESS, "Pos", "Nrm", "Rough", "Wet", "Snow")
    else:
        write(COLOUR, FLOAT3, P.MP_BASE_COLOR, "Pos", "Nrm", "Tint", "Grain", "Wet", "Snow")
        write(ROUGH, FLOAT1, P.MP_ROUGHNESS, "Pos", "Nrm", "Rough", "Wet", "Snow")
    if see_through:
        assert lib.connect_material_property(scalar("Opacity", 0.3), "", P.MP_OPACITY)
    else:
        write(NORMAL, FLOAT3, P.MP_NORMAL, "Pos", "Nrm", "Tim", "Grain", "Ripple", "Wet")
        if not land and not folk:
            write(SWAY, FLOAT3, P.MP_WORLD_POSITION_OFFSET, "Pos", "Foot", "Tim", "Wnd", "Sway")
    lib.recompile_material(m)
    assert unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False), "could not save " + path
    unreal.log("Made " + path)


def make_card(name, code, glows, colour, strength):
    path = "/Game/Horizon/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    m = tools.create_asset(name, "/Game/Horizon", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("used_with_instanced_static_meshes", True)
    m.set_editor_property("two_sided", True)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE if glows else unreal.BlendMode.BLEND_TRANSLUCENT)
    if glows:
        m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)

    def node(kind, y, **values):
        e = lib.create_material_expression(m, kind, -900, y)
        for key, value in values.items():
            e.set_editor_property(key, value)
        return e

    tint = node(unreal.MaterialExpressionVectorParameter, 480, parameter_name="Color", default_value=unreal.LinearColor(*colour, 1))
    source = {
        "Pos": node(unreal.MaterialExpressionWorldPosition, 0), "Uv": node(unreal.MaterialExpressionTextureCoordinate, 120),
        "Tim": node(unreal.MaterialExpressionTime, 240), "Strength": node(unreal.MaterialExpressionScalarParameter, 360, parameter_name="Strength", default_value=strength),
    }
    if glows:
        source["Tint"] = tint
    shape = lib.create_material_expression(m, unreal.MaterialExpressionCustom, -400, 200)
    inputs = []
    for n in source:
        i = unreal.CustomInput()
        i.set_editor_property("input_name", n)
        inputs.append(i)
    shape.set_editor_property("inputs", inputs)
    shape.set_editor_property("output_type", FLOAT3 if glows else FLOAT1)
    shape.set_editor_property("code", code)
    for n, e in source.items():
        assert lib.connect_material_expressions(e, "", shape, n), "%s: could not connect %s" % (name, n)
    P = unreal.MaterialProperty
    if glows:
        assert lib.connect_material_property(shape, "", P.MP_EMISSIVE_COLOR)
    else:
        assert lib.connect_material_property(tint, "", P.MP_BASE_COLOR)
        assert lib.connect_material_property(shape, "", P.MP_OPACITY)
    lib.recompile_material(m)
    assert unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False), "could not save " + path
    unreal.log("Made " + path)


def make_moon(name):
    path = "/Game/Horizon/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    m = tools.create_asset(name, "/Game/Horizon", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("two_sided", True)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("used_with_instanced_static_meshes", True)  # glowgrass
    source = {
        "Corner": lib.create_material_expression(m, unreal.MaterialExpressionVertexColor, -900, 0),
        "Nrm": lib.create_material_expression(m, unreal.MaterialExpressionVertexNormalWS, -900, 120),
    }
    for n, value in (("Flat", 0.0), ("Strength", 3.5)):
        source[n] = lib.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -900, 240 + 120 * len(source))
        source[n].set_editor_property("parameter_name", n)
        source[n].set_editor_property("default_value", value)
    source["Sun"] = lib.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -900, 800)
    source["Sun"].set_editor_property("parameter_name", "Sun")
    source["Sun"].set_editor_property("default_value", unreal.LinearColor(0, 0, 1, 1))
    lit = lib.create_material_expression(m, unreal.MaterialExpressionCustom, -400, 200)
    inputs = []
    for n in source:
        i = unreal.CustomInput()
        i.set_editor_property("input_name", n)
        inputs.append(i)
    lit.set_editor_property("inputs", inputs)
    lit.set_editor_property("output_type", FLOAT3)
    lit.set_editor_property("code", MOON)
    for n, e in source.items():
        assert lib.connect_material_expressions(e, "", lit, n), "%s: could not connect %s" % (name, n)
    assert lib.connect_material_property(lit, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    lib.recompile_material(m)
    assert unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False), "could not save " + path
    unreal.log("Made " + path)


def make_thread(name):
    path = "/Game/Horizon/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    m = tools.create_asset(name, "/Game/Horizon", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("two_sided", True)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ALPHA_COMPOSITE)  # bright threads add their light and hide nothing, dark ones cover
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("enable_responsive_aa", True)
    corner = lib.create_material_expression(m, unreal.MaterialExpressionVertexColor, -900, 0)
    uv = lib.create_material_expression(m, unreal.MaterialExpressionTextureCoordinate, -900, 200)
    strength = lib.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -900, 320)
    strength.set_editor_property("parameter_name", "Strength")
    strength.set_editor_property("default_value", 6.0)
    for code, gives, target in ((THREAD, FLOAT3, unreal.MaterialProperty.MP_EMISSIVE_COLOR), (THREAD_EDGE, FLOAT1, unreal.MaterialProperty.MP_OPACITY)):
        e = lib.create_material_expression(m, unreal.MaterialExpressionCustom, -400, 200)
        inputs = []
        for n in ("Corner", "Fade", "Uv", "Strength"):
            i = unreal.CustomInput()
            i.set_editor_property("input_name", n)
            inputs.append(i)
        e.set_editor_property("inputs", inputs)
        e.set_editor_property("output_type", gives)
        e.set_editor_property("code", code)
        for n, other, pin in (("Corner", corner, ""), ("Fade", corner, "A"), ("Uv", uv, ""), ("Strength", strength, "")):
            assert lib.connect_material_expressions(other, pin, e, n), "%s: could not connect %s" % (name, n)
        assert lib.connect_material_property(e, "", target)
    lib.recompile_material(m)
    assert unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False), "could not save " + path
    unreal.log("Made " + path)


make_thread("M_Thread")
make_moon("M_Moon")
make_card("M_Flame", FLAME, True, (1.0, 0.2, 0.025), 3.0)
make_card("M_Smoke", SMOKE, False, (0.05, 0.045, 0.04), 0.45)
make("M_Paint")
make("M_Cloth", two_sided=True)
make("M_Land", land=True)
make("M_Folk", folk=True)
make("M_Leaf", two_sided=True, leaf=True)
make("M_Drop", see_through=True)
unreal.log("MATERIALS DONE")
