# Rendering

- **World.** Built at run time in an empty map. Terrain shapes live in `Scenery.cpp`. `Tools/bake.sh` saves them as 22 static meshes in `Content/Sky/Look/Land` so Nanite, distance fields and Lumen can use them. Collision still comes from the computed wedges. `-SkyLive` uses the computed terrain instead; that fallback gets no distance fields. **Run the bake again after changing Scenery.cpp.**
- **Plants and props.** Instanced meshes. Grass and flowers cast no shadows and are left out of bounce light. Leaf canopies are also left out, because they blocked the sky from their own leaves.
- **Sky.** A painted dome. It is excluded from ray tracing and distance fields; otherwise light rays hit it and return black.
- **Light.** One sun with virtual shadow maps, a captured sky light, fog, a few small lamps.
- **Materials.** Written by `Tools/Look.py` from code. Textures by `Tools/Textures.py`, models by `Tools/Kit.py`. All original.
- **Quality.** `Config/DefaultScalability.ini` changes engine quality levels. `GraphicsKit.h` maps five presets onto them. Ray tracing is set with GameOverride priority, because the project default silently outranks a normal game setting.
- **Startup.** `AHorizon::Settle` keeps a title cover up until no shader work is left, at most 90 seconds. Unreal does not draw objects whose shaders are not ready.
- **Shader targets.** Shader Model 6 for DirectX 12, plus Shader Model 5 for older cards. Only Shader Model 6 was tested.
