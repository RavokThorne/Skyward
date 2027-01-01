# Contributing

Bug reports, ideas and pull requests are welcome.

1. Open an issue first for anything large.
2. Make the change and run `sh Tools/build.sh`.
3. Package with `python Tools/package.py NAME`. It never overwrites a build.
4. Run `sh Tools/checks.sh Builds/NAME/Windows/Skyward.exe`. Every line should say `fail 0`. It takes about two minutes.
5. Look at the game too. Tests can pass while something looks wrong.

## Changing the art
Models, textures and music come from scripts. Edit the script, not the result.

| To change | Edit | Then run |
|---|---|---|
| Models | `Tools/Kit.py` | `blender -b --factory-startup -P Tools/Kit.py -- Art/Kit NAME`, then `SKY_LOOK=kit SKY_KIT=NAME sh Tools/look.sh` |
| Textures | `Tools/Textures.py` | `python Tools/Textures.py Art/Textures NAME`, then `SKY_LOOK=tex sh Tools/look.sh` |
| Materials | `Tools/Look.py` | `SKY_MAT=NAME sh Tools/look.sh` |
| Terrain | `Source/Skyward/Scenery.cpp` | `sh Tools/build.sh`, then `sh Tools/bake.sh` |
| Music | `Tools/Compose.py` | `python Tools/Compose.py -- Audio/HighIsles.wav`, then import it in the editor |

Imported assets store the full path of their source file, which can include your Windows username. To avoid that, map `Art` to a drive letter with `subst` and set `SKY_ART` to it before running `look.sh`.

Only add work you made yourself or may license under MIT. By contributing you agree to release your work under this project's license.
