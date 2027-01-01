"""Run with UnrealEditor-Cmd -run=pythonscript. Existing assets are preserved."""
import unreal as u

edit = u.MaterialEditingLibrary
assets = u.EditorAssetLibrary
for name, lit, strength in [('Meadow', True, 0.56), ('Dawn', False, 1.0), ('Beacon', False, 6.0)]:
    path = '/Game/Sky/' + name
    if assets.does_asset_exist(path):
        continue
    mat = u.AssetToolsHelpers.get_asset_tools().create_asset(name, '/Game/Sky', u.Material, u.MaterialFactoryNew())
    mat.set_editor_property('two_sided', True)
    if not lit:
        mat.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)
    color = edit.create_material_expression(mat, u.MaterialExpressionVertexColor, -600, 0)
    if lit:
        assert edit.connect_material_property(color, '', u.MaterialProperty.MP_BASE_COLOR)
    gain = edit.create_material_expression(mat, u.MaterialExpressionMultiply, -290, 180)
    gain.set_editor_property('const_b', strength)
    assert edit.connect_material_expressions(color, '', gain, 'A')
    assert edit.connect_material_property(gain, '', u.MaterialProperty.MP_EMISSIVE_COLOR)
    edit.recompile_material(mat)
    assert assets.save_loaded_asset(mat, False)
    u.log('SKY_ASSET ' + path)
