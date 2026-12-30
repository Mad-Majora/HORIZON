"""Makes the project's materials. Run inside Unreal by in-engine.sh, or from the editor's Python console.

M_Paint   everything solid: a colour with grain, which rain darkens and snow covers
M_Cloth   the same, seen from both sides
M_Flame   glowing fire with soft edges
M_Smoke   dark puffs with soft edges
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
COLOUR = NOISE + """
float g = z.f(Pos / 28), big = z.n(Pos / 410);
float3 c = Tint * lerp(1.0, 0.7 + 0.6 * (0.6 * g + 0.4 * big), Grain);
c *= 1 - 0.45 * Wet * smoothstep(0.1, 0.7, Nrm.z) - 0.12 * Wet;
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
d = z.back(d) * Grain * 0.4 * level;
float2 w = Pos.xy / 100;
d.xy += Ripple * float2(cos(w.x * 2.1 + w.y * 0.9 + Tim * 1.3) + 0.6 * cos(w.x * 5.3 - w.y * 2.2 + Tim * 2.1), cos(w.y * 2.4 - w.x * 0.7 + Tim * 1.1) + 0.6 * cos(w.y * 4.9 + w.x * 1.7 + Tim * 2.4));
return normalize(Nrm - (d - Nrm * dot(d, Nrm)));
"""
# The town lies flat at height zero, so height above it says how far up a tree a point is.
SWAY = """
float up = max(Pos.z + 15, 0) / 1000, phase = dot(Pos.xy, float2(0.0021, 0.0017));
float s = 0.6 + 0.4 * sin(Tim * 1.7 + phase) + 0.15 * sin(Tim * 4.3 + phase * 3.1);
return float3(Wnd.xy * (Sway * up * up * s), 0);
"""

# Bright where the ball faces the viewer and gone at its rim, so that many overlapping balls read as one fire or cloud.
SOFT = NOISE + """
float face = saturate(abs(dot(normalize(Nrm), Cam)));
float churn = z.f((Pos - float3(0, 0, Rise * Tim)) / Lump);
return pow(face, 2.2) * smoothstep(0.25, 0.75, churn * 0.7 + face * 0.4);
"""

lib = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
FLOAT1, FLOAT3 = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3


def make(name, two_sided=False, see_through=False):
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
    }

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
            assert lib.connect_material_expressions(source[n], "", e, n), "%s: could not connect %s" % (name, n)
        assert lib.connect_material_property(e, "", target), "%s: could not connect %s" % (name, target)

    P = unreal.MaterialProperty
    write(COLOUR, FLOAT3, P.MP_BASE_COLOR, "Pos", "Nrm", "Tint", "Grain", "Wet", "Snow")
    write(ROUGH, FLOAT1, P.MP_ROUGHNESS, "Pos", "Nrm", "Rough", "Wet", "Snow")
    if see_through:
        assert lib.connect_material_property(scalar("Opacity", 0.3), "", P.MP_OPACITY)
    else:
        write(NORMAL, FLOAT3, P.MP_NORMAL, "Pos", "Nrm", "Tim", "Grain", "Ripple", "Wet")
        write(SWAY, FLOAT3, P.MP_WORLD_POSITION_OFFSET, "Pos", "Tim", "Wnd", "Sway")
    lib.recompile_material(m)
    assert unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False), "could not save " + path
    unreal.log("Made " + path)


def make_soft(name, glows, lump, rise, strength):
    path = "/Game/Horizon/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    m = tools.create_asset(name, "/Game/Horizon", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("used_with_instanced_static_meshes", True)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE if glows else unreal.BlendMode.BLEND_TRANSLUCENT)
    if glows:
        m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)

    def node(kind, y, **values):
        e = lib.create_material_expression(m, kind, -900, y)
        for key, value in values.items():
            e.set_editor_property(key, value)
        return e

    def scalar(called, value, y):
        return node(unreal.MaterialExpressionScalarParameter, y, parameter_name=called, default_value=value)

    source = {
        "Pos": node(unreal.MaterialExpressionWorldPosition, 0), "Nrm": node(unreal.MaterialExpressionVertexNormalWS, 120),
        "Cam": node(unreal.MaterialExpressionCameraVectorWS, 240), "Tim": node(unreal.MaterialExpressionTime, 360),
        "Lump": scalar("Lump", lump, 480), "Rise": scalar("Rise", rise, 600),
    }
    soft = lib.create_material_expression(m, unreal.MaterialExpressionCustom, -500, 200)
    inputs = []
    for n in source:
        i = unreal.CustomInput()
        i.set_editor_property("input_name", n)
        inputs.append(i)
    soft.set_editor_property("inputs", inputs)
    soft.set_editor_property("output_type", FLOAT1)
    soft.set_editor_property("code", SOFT)
    for n, e in source.items():
        assert lib.connect_material_expressions(e, "", soft, n), "%s: could not connect %s" % (name, n)

    def times(a, b, y):
        e = lib.create_material_expression(m, unreal.MaterialExpressionMultiply, -200, y)
        assert lib.connect_material_expressions(a, "", e, "A") and lib.connect_material_expressions(b, "", e, "B")
        return e

    P = unreal.MaterialProperty
    tint = node(unreal.MaterialExpressionVectorParameter, 720, parameter_name="Color", default_value=unreal.LinearColor(1, 1, 1, 1))
    shown = times(soft, scalar("Strength", strength, 840), 200)
    if glows:
        assert lib.connect_material_property(times(tint, shown, 400), "", P.MP_EMISSIVE_COLOR)
    else:
        assert lib.connect_material_property(tint, "", P.MP_BASE_COLOR)
        assert lib.connect_material_property(shown, "", P.MP_OPACITY)
    lib.recompile_material(m)
    assert unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False), "could not save " + path
    unreal.log("Made " + path)


make_soft("M_Flame", True, 45.0, 260.0, 60.0)
make_soft("M_Smoke", False, 160.0, 90.0, 0.35)
make("M_Paint")
make("M_Cloth", two_sided=True)
make("M_Drop", see_through=True)
unreal.log("MATERIALS DONE")
