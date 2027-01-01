"""Author the high clouds for Skyward. Preserve existing saved material assets."""
import unreal as u

edit = u.MaterialEditingLibrary
path = "/Game/Sky/Cirrus"
if u.EditorAssetLibrary.does_asset_exist(path):
    raise RuntimeError("Cirrus already exists")
mat = u.AssetToolsHelpers.get_asset_tools().create_asset(
    "Cirrus", "/Game/Sky", u.Material, u.MaterialFactoryNew())
mat.set_editor_property("two_sided", True)
mat.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)

def node(cls, x, y):
    return edit.create_material_expression(mat, cls, x, y)

pos = node(u.MaterialExpressionCameraPositionWS, -1250, 0)
view = node(u.MaterialExpressionCameraVectorWS, -1250, -170)
sky = node(u.MaterialExpressionVertexColor, -1250, -340)
clock = node(u.MaterialExpressionTime, -1250, 280)
cloud = node(u.MaterialExpressionCustom, -900, 0)
inputs = []
for name in ["Place", "Seconds", "EyeRay", "Horizon"]:
    value = u.CustomInput()
    value.set_editor_property("input_name", name)
    inputs.append(value)
cloud.set_editor_property("inputs", inputs)
cloud.set_editor_property("output_type", u.CustomMaterialOutputType.CMOT_FLOAT3)
cloud.set_editor_property("description", "High isles - wind and density")
cloud.set_editor_property("code", """
// Integrate a wind-blown 3D density field between 330 and 495 metres.
float3 ray = -normalize(EyeRay);
if(ray.z < .105) return Horizon.rgb;
float3 light = 0;
float visibility = 1;
float amount = smoothstep(.105,.32,ray.z);
float edge = saturate(dot(ray,normalize(float3(1,.26,.16))));
[unroll] for(int i=0;i<10;i++) {
    float t = (i+.5)*.1;
    float dist = (33000 + 16500*t - Place.z) / ray.z;
    float3 p = (Place + dist*ray) * .000088;
    p.x += Seconds * .021;
    p.z *= 1.7;
    float3 q = p + .43 * sin(p.yzx * 1.55);
    float wave = sin(q.x) + cos(q.y*1.24) + .5*sin(q.z+q.y-q.x);
    wave += dot(sin(q * 3.3 + cos(p.yzx * 4.5)),float3(.26,.24,.19));
    wave += .11*dot(cos(p * 8.1),sin(p.yzx * 10.1));
    float density = saturate(wave - .34 - 5.3*(t-.5)*(t-.5));
    float opacity = 1-exp(-density * .34 * amount / ray.z);
    float3 tint = lerp(float3(.58,.39,.61),float3(1.7,1.28,1.03),saturate(t+.16-.29*density));
    tint += pow(edge,9)*float3(.44,.23,.08);
    light += tint * visibility * opacity;
    visibility *= 1-opacity;
}
return light + visibility*Horizon.rgb;
""")
assert edit.connect_material_expressions(pos, "", cloud, "Place")
assert edit.connect_material_expressions(clock, "", cloud, "Seconds")
assert edit.connect_material_expressions(view, "", cloud, "EyeRay")
assert edit.connect_material_expressions(sky, "", cloud, "Horizon")
assert edit.connect_material_property(cloud, "", u.MaterialProperty.MP_EMISSIVE_COLOR)
edit.recompile_material(mat)
assert u.EditorAssetLibrary.save_loaded_asset(mat, False)
u.log("SKY_ASSET " + path)
