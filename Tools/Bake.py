"""Save the computed terrain as static meshes. Run with Tools/bake.sh after changing Scenery.cpp."""
import unreal
n = unreal.SkyBake.run()
unreal.log(f"SKY_BAKE saved {n} of 22")
