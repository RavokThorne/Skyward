# Skyward

[![Latest release](https://img.shields.io/github/v/release/RavokThorne/Skyward?label=release&color=f28c28)](https://github.com/RavokThorne/Skyward/releases/latest)
[![MIT License](https://img.shields.io/badge/license-MIT-4b4a7a)](LICENSE)
![Unreal Engine 5.9](https://img.shields.io/badge/Unreal%20Engine-5.9-4b4a7a)
![Windows](https://img.shields.io/badge/platform-Windows-4b4a7a)

A third-person flying game about a winged traveler, three floating islands and a missing sunrise. Built in Unreal Engine 5.9 with C++. Every model, texture, sound and the music are made by code in this repository.

![Skyward's title screen](docs/images/title.jpg)

![Takeoff, sprint, bank, dive and a ring race](docs/images/motion.jpg)

## What's in it
- **Flight:** momentum from dives, level sprinting, gliding, dashes, and wings that flap and react to the air.
- **Story:** find 18 sun fragments across the islands and bring the sun back to the temple.
- **Eight missions** with bronze, silver and gold times.
- **Five graphics presets**, from Performance to Cinematic, with Lumen lighting and optional hardware ray tracing.
- **Keyboard and mouse or controller**, each with its own sensitivity settings.

## Download
Get the Windows zip from the [latest release](https://github.com/RavokThorne/Skyward/releases/latest), extract the whole folder and open `Skyward.exe`. The game isn't signed, so Windows may ask you to confirm with **More info**, then **Run anyway**.

## Build it yourself
You need 64-bit Windows, [Unreal Engine 5.9](https://www.unrealengine.com/), Visual Studio with the C++ game tools, [Git Bash](https://git-scm.com/) and Python 3.

```sh
sh Tools/build.sh                      # compile the editor target
python Tools/package.py Skyward-1.0    # package the game into Builds/
```

Then open `Play Skyward.cmd`. Set `UE_ROOT` if Unreal isn't in `C:\Program Files\Epic Games\UE_5.9`. The first start takes around half a minute while the graphics card is prepared.

To work in the editor, open `Skyward.uproject` and press Play. The world is built when the game starts, so the map itself is empty.

## Controls

| Action | Keyboard and mouse | Controller |
|---|---|---|
| Move, look | WASD, mouse | Left and right stick |
| Take off or drop | F | Y |
| Jump or rise | Space | A |
| Descend and land | Left Ctrl | B |
| Run or sprint | Left Shift | Right trigger |
| Dash in the air | E | X |
| Glide | Hold G | Hold left trigger |
| Pause | Esc | Menu |

## Performance
Native 4K, 100% render scale, RTX 5070 and Ryzen 7 9800X3D. Average FPS / slowest 1%.

| Preset | High flight | Among trees | Opening view |
|---|---|---|---|
| Performance | 122 / 96 | 98 / 85 | 96 / 85 |
| Balanced | 108 / 83 | 86 / 74 | 83 / 74 |
| Ultra | 97 / 76 | 76 / 66 | 74 / 68 |
| Extreme | 68 / 49 | 44 / 37 | 43 / 41 |
| Cinematic | 48 / 35 | 32 / 22 | 33 / 32 |

One PC only. All runs are in [docs/benchmarks.csv](docs/benchmarks.csv).

## Find your way around

| Path | Contents |
|---|---|
| `Source/Skyward/Flight.cpp`, `Plumage.cpp` | Movement, camera, wings, steps and trails |
| `Source/Skyward/Islands.cpp`, `Scenery.cpp` | The world, story and test routes |
| `Source/Skyward/Trials.cpp` | Missions |
| `Source/Skyward/Horizon.cpp` | Menus and HUD |
| `Source/Skyward/Breeze.cpp` | Sound, synthesized while playing |
| `Tools/` | Scripts that make the art, build, package and test |

More: [rendering](docs/RENDERING.md), [contributing](CONTRIBUTING.md), [known limitations](docs/KNOWN_LIMITATIONS.md).

## License
Code, art and audio in this repository are under the [MIT License](LICENSE). Unreal Engine is not included and has its own [license from Epic](https://www.unrealengine.com/eula).

Skyward is an independent project and isn't connected to any other game with a similar name.
