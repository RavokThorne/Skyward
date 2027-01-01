"""Author Grove (wind) and Falls (flowing water) materials and import the original score. Existing assets are preserved."""
import unreal as u
from pathlib import Path
edit, lib = u.MaterialEditingLibrary, u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
def custom(mat, code, names, kind, x, y):
    n = edit.create_material_expression(mat, u.MaterialExpressionCustom, x, y)
    rows = []
    for name in names:
        c = u.CustomInput(); c.set_editor_property("input_name", name); rows.append(c)
    n.set_editor_property("inputs", rows); n.set_editor_property("output_type", kind); n.set_editor_property("code", code)
    return n
def base(name):
    path = "/Game/Sky/" + name
    if lib.does_asset_exist(path): return None
    m = tools.create_asset(name, "/Game/Sky", u.Material, u.MaterialFactoryNew()); m.set_editor_property("two_sided", True)
    e = lambda c, x, y: edit.create_material_expression(m, c, x, y)
    return m, e(u.MaterialExpressionVertexColor, -900, 0), e(u.MaterialExpressionWorldPosition, -900, 200), e(u.MaterialExpressionTime, -900, 400)
def glow(m, src):
    g = edit.create_material_expression(m, u.MaterialExpressionMultiply, -200, 180); g.set_editor_property("const_b", .56)
    assert edit.connect_material_property(src, "", u.MaterialProperty.MP_BASE_COLOR)
    assert edit.connect_material_expressions(src, "", g, "A") and edit.connect_material_property(g, "", u.MaterialProperty.MP_EMISSIVE_COLOR)
def done(m, name):
    edit.recompile_material(m); assert lib.save_loaded_asset(m, False); u.log("SKY_ASSET " + name)
r = base("Grove")
if r:
    m, col, pos, clock = r
    glow(m, col)
    w = custom(m, """// Only green foliage moves. Gold trim, banners and stone share this mesh and stay still.
float leaf = saturate((Tint.g - max(Tint.r,Tint.b)) * 9);
float2 a = Place.xy * .0021;
float gust = .6 + .4*sin(a.x*.31 + Seconds*.37);
float2 sway = float2(sin(a.x + a.y*.7 + Seconds*1.30), cos(a.y*1.1 - a.x*.4 + Seconds*1.05));
sway += .35*float2(sin(Place.y*.031 + Seconds*3.1), sin(Place.x*.027 + Seconds*2.7));
return float3(sway * 6.5 * gust * leaf, 0);""", ["Tint", "Place", "Seconds"], u.CustomMaterialOutputType.CMOT_FLOAT3, -550, 300)
    for s, k in ((col, "Tint"), (pos, "Place"), (clock, "Seconds")): assert edit.connect_material_expressions(s, "", w, k)
    assert edit.connect_material_property(w, "", u.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    done(m, "Grove")
r = base("Falls")
if r:
    m, col, pos, clock = r
    nrm = edit.create_material_expression(m, u.MaterialExpressionVertexNormalWS, -900, 560)
    f = custom(m, """// Vertical sheets carry falling streaks. Level water carries slow crossing ripples.
float flat_ = smoothstep(.55,.9,abs(Up.z));
float across = Place.x*.83 + Place.y*.55;
float drop = Place.z + Seconds*1500 + 90*sin(across*.011);
float s = sin(across*.043 + sin(drop*.0016)*1.4) * sin(across*.0171 + 2) + .6*sin(across*.097 + sin(drop*.0031));
float foam = smoothstep(.25,1.15, s + .55*sin(drop*.0043 + across*.02) + .35*sin(drop*.0117 - across*.013));
float2 q = Place.xy*.0062;
float rip = sin(q.x + 1.7*sin(q.y*.8 + Seconds*.5) + Seconds*.7) * sin(q.y*1.3 + 1.4*sin(q.x*.7 - Seconds*.4) - Seconds*.55);
float glint = smoothstep(.55,.95,rip);
float amount = lerp(foam*.62, glint*.34, flat_);
float3 deep = Tint.rgb * lerp(.90, .96, flat_);
return lerp(deep, float3(.93,.98,1), amount);""", ["Tint", "Place", "Seconds", "Up"], u.CustomMaterialOutputType.CMOT_FLOAT3, -550, 0)
    for s, k in ((col, "Tint"), (pos, "Place"), (clock, "Seconds"), (nrm, "Up")): assert edit.connect_material_expressions(s, "", f, k)
    glow(m, f)
    done(m, "Falls")
if not lib.does_asset_exist("/Game/Sky/HighIsles"):
    t = u.AssetImportTask(); t.filename = str(Path(u.Paths.project_dir()).resolve() / "Audio/HighIsles.wav"); t.destination_path = "/Game/Sky"; t.automated = True; t.save = False
    tools.import_asset_tasks([t])
    w = u.load_asset("/Game/Sky/HighIsles"); w.set_editor_property("looping", True); assert lib.save_loaded_asset(w, False)
    u.log("SKY_ASSET HighIsles %.2f" % w.get_editor_property("duration"))
