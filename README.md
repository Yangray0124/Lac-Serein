# Lac Serein

Two fictional mountain circuits for Windows x64, to look around or to race on: Lac Serein, 9.57 km around a Swiss lake, and Momiji Pass, 6.77 km of Japanese mountain road among maples, along a stream and below a snow-capped volcano.

![Start of a race in front of the grandstand](Media/start.gif)

| | |
| --- | --- |
| ![Into the avalanche gallery at sunset](Media/sunset.gif) | ![Six cars on a wet road after the rain](Media/rain.gif) |
| Golden hour, seen from the roll hoop | After the rain |
| ![Night race under floodlights](Media/night.gif) | ![The red train on the viaduct](Media/viaduct.gif) |
| Night race | The mountain railway |

All recorded in the game.

## Play

The short way: open PowerShell from the Start menu and paste this line. It downloads the newest release, unpacks it and puts a shortcut on the desktop. The same line later brings the game up to date and leaves settings, records and replays as they are.

```powershell
irm https://raw.githubusercontent.com/Yangray0124/Lac-Serein/main/Tools/install.ps1 | iex
```

Or **[download LacSerein.zip](https://github.com/Yangray0124/Lac-Serein/releases/latest/download/LacSerein.zip)**, unpack the whole folder and start `Play.cmd`. Do not take Source code from the [releases](https://github.com/Yangray0124/Lac-Serein/releases), which holds no game to start. Nothing has to be installed. The first start takes a minute or two.

It needs Windows 10 or 11, 64 bit, a processor with AVX and F16C, as in most since 2012, and graphics with DirectX 12 and shader model 6. The game looks at the graphics card and chooses one of three qualities. QUALITY in the settings changes it, and `Play in low quality.cmd` starts in the lightest one.

| Quality | Chosen for | RTX 4060 Laptop, 1920 x 1080 |
| --- | --- | --- |
| HIGH | 8 GB of graphics memory | about 51 frames a second, 45 at night |
| MEDIUM | 6 GB | about 70 |
| LOW | less, and graphics built into the processor | about 125 with 720 lines |

LOW has less grass and no reflections in the lake. It looks for the size of the picture that suits the computer, from 1080 lines down to 400, and begins with 720. MEDIUM and LOW are enlarged to the screen by FidelityFX Super Resolution 2. On the graphics built into a Core i9-13900H LOW reaches about 19 frames a second with 720 lines and 23 to 28 once it has chosen its size.

The program is not signed, so Windows may warn about an unknown publisher. Choose More info, then Run anyway.

## Build

1. Install Git, Python 3 and Visual Studio 2022 Build Tools with MSVC x64, the Windows SDK, CMake 3.26 or newer and Ninja.
2. `pip install numpy scipy pillow shapely opencv-python`
3. Clone both repositories into the same folder. The second one has to be called Engine.

   ```
   git clone https://github.com/Yangray0124/Lac-Serein.git
   git clone https://github.com/Yangray0124/lac-serein-engine.git Engine
   ```

4. Run build.cmd in Engine once. It fetches Wicked Engine.
5. Run build.cmd here, then run.cmd. The first build also makes the terrain, plants and pictures.

`python -B Tools/package.py` packs the built game into Build/LacSerein.zip for a release, with the parts of the C++ runtime the program asks for. `Tools/install.ps1` takes the newest release from GitHub and installs or updates it. Add `-Zip` with a LacSerein.zip to install that one, and `-Folder` for another place.

## Looking around

R starts or pauses the 32 m/s camera tour. B toggles motion blur. G toggles the grading LUT. Home shows the panorama, F4 visits the bridge, F8 restores (96,50,-67), F11 faces south from the north shore. F5 adds volumetric clouds over the photographic sky.

T switches to the next mood behind a short fade: clear afternoon, morning mist, golden hour, after the rain, blue hour, night race. Y changes the mood every 75 seconds. Alt+Enter toggles borderless full screen. Pass a mood name to start in it, for example `SereinViewer.exe dx12 golden`. Assets/Sky/moods.txt holds every mood setting, including the wind speed in metres per second. Rebuild after changing a sun, shade or grade line, because Tools/daylight.py bakes them.

Run python -B Tools/validate_serein.py for offline mesh, route and vegetation checks. Use python -B Tools/plot_serein.py to regenerate Build/Serein/Circuit.png.

## Racing

Press Enter in the viewer, or start with `SereinViewer.exe dx12 race`. The game loads behind a cover that shows one car on both circuits. The menu opens in the garage. CIRCUIT chooses between Lac Serein and Momiji Pass. START shows a picture of the circuit and then the grid. For the other circuit the game starts again behind that picture, which takes up to a minute, and goes straight to the race. The words `momiji` and `serein` do the same on the command line. The menu offers a race against five cars over 1, 2, 3 or 5 laps, a time trial with the ghost of your best lap, and free driving.

| Key | Gamepad | Action |
| --- | --- | --- |
| W, S or up, down | Right, left trigger | Throttle, brake and reverse |
| A, D or left, right | Left stick | Steer |
| Space | Right shoulder | Drift, together with a direction |
| C | Y | Camera: near, far, roll hoop, helmet, trackside |
| V | Left shoulder | Look back |
| R | X | Put the car back on the road |
| L | | Racing line on or off. Yellow and red ask for less speed |
| P or Esc | Start | Pause, with controls, settings and the way out |
| F1 | | Display on or off |
| H | | Headlights. By themselves they burn at night, at dusk and in the wet |
| M | | Sound |
| T | | Next mood |

A key turns the car only while it is down. When it is let go the car goes straight on in the direction it points, and the other key turns it back. The gamepad always steers directly. Holding Space sets the tail loose above 40 km/h: the direction keys then choose the angle of the drift, the other key swings the car over, and after letting go it grips again and drives where its nose points. Drifting tyres leave marks and smoke, and the exhaust spits flames when the gears change, when the throttle closes and while the wheels spin. The best time trial lap is kept in Build/records.bin. A lap with a reset does not count.

The guard rail stands only along the lake, above steep ground, on bridges and in the shelters. Everywhere else the car can leave the road and drive over the land until a trunk, a rock, a building or a steep bank stops it. A time trial lap does not count once the car is more than 9.3 m from the middle of the road. A shortcut of over 120 m puts the car back where it left the road, except in free driving, and so does the lake after a moment.

Every race, time trial and free drive of more than 15 seconds is recorded in Build/Replays, about 1.8 MB for a lap with six cars. REPLAYS in the menu lists the last 30 runs with place, times, speeds and the way of the car. K keeps a run beyond those 30. REPLAY on the page after the finish opens the run that has just ended.

| Key in a replay | Action |
| --- | --- |
| Space | Play or pause |
| Left, right | Five seconds back or on. The line at the bottom can be dragged as well |
| Up, down | Speed, from an eighth to four times |
| C | Camera: automatic, chase, far, roll hoop, helmet, roadside, aerial, front, side, orbit with the mouse |
| Tab | The next car |
| D, F1 | Display of the race, all display |
| T | Weather |
| I, O | Beginning and end of a part |
| E | Save a video: the whole run, the best lap or the marked part |
| Esc | Back |

A video has 1920 x 1080 pixels, 60 pictures a second and sound, as H.264 in an MP4 of about 2.3 MB a second. It goes to the folder Lac Serein in the Videos folder of the account. Nothing has to be installed for it. The speed of the computer changes only how long it takes, not the video.

Escape opens the same page everywhere, during the tour, in the race menu and in a race. CONTROLS shows all keys on a keyboard and a gamepad, SETTINGS holds racing line, camera, sound, display, weather, headlights, motion blur, quality and window, and QUIT GAME asks once before it closes the program. Arrow keys, mouse and gamepad all work. Settings are kept in Build/settings.txt, except weather and window. QUALITY changes the size of the picture, the shadows and the reflections at once. Grass, trees and textures follow at the next start.

Engine, wind, tyres, gravel and crowd are [recordings](Assets/Audio/README.md). The engine is by EvanBoyerman under CC BY 4.0, everything else is CC0. The typeface is drawn by Tools/typeface.py.

The weather NIGHT RACE lights the circuit with floodlights, lamps in the stands and at the houses, and headlights on every car. Tools/lamps.py decides where the masts stand.

## Circuit detail and performance

`run.cmd` renders at the window's native size. `run-performance.cmd` starts in MEDIUM: 720 lines enlarged by FidelityFX Super Resolution 2, smaller shadow maps and fewer blades of grass. The words `low`, `medium` and `high` on the command line go before the setting, and `igpu` uses the graphics of the processor. Tests are drawn in HIGH unless one of these words says otherwise. Every start notes its choice in Build/quality.txt, and LOW adds every new size of the picture. All launch in borderless full screen, so the output matches the monitor. Use R to start the camera tour.

Run these commands separately from Build after a successful Release build. Each test exits automatically and replaces viewer.log and log.txt. Archive lap.csv between fixed-distance runs.

| Command | Output |
| --- | --- |
| `SereinViewer.exe dx12 alwaysactive laptest` | Native 1920×1080, lap.csv every 3 metres |
| `SereinViewer.exe dx12 alwaysactive laptest medium` | 1280×720 internal, 1920×1080 output, lap.csv |
| `SereinViewer.exe dx12 alwaysactive laptest quick` | Ten stretches of 270 metres in half a minute, their average frame times in viewer.log. For comparing two versions, not for the record. With `profile` as profile-0 to profile-9.jpg |
| `SereinViewer.exe dx12 alwaysactive laptest profile` | Per-pass timings in profile-1 to profile-3.jpg, not a benchmark |
| `SereinViewer.exe dx12 alwaysactive tourtest medium` | Continuous 32 m/s tour, tour.csv |
| `SereinViewer.exe dx12 alwaysactive look` | 16 fixed 1920×1080 views as look-day-*.jpg. Add `moods` for all moods, or view names such as `face wall`, `meadow yard verge` or `shelter cafe shop` for only those |
| `SereinViewer.exe dx12 alwaysactive look scan` | Both roadsides every 400 m as scan-120-left.jpg and so on, 48 images |
| `SereinViewer.exe dx12 alwaysactive survey` | 17 roadside, transport and harbour JPGs |
| `SereinViewer.exe dx12 alwaysactive boats` | Excursion boat, moored yachts and open water as boats-0 to boats-9.jpg, heading and wave height in viewer.log |
| `SereinViewer.exe dx12 alwaysactive forestcheck` | Modelled against distant trees from one spot, sunlit and backlit, as six forest-*.jpg |
| `SereinViewer.exe dx12 alwaysactive specimens` | The eight kinds of tree as specimen-0 to specimen-7.jpg, then 30 stills each in a light breeze and in a storm as wind-*.jpg, with scene times in viewer.log |
| `SereinViewer.exe dx12 alwaysactive racetest` | A computer-driven race of one lap as race-*.jpg with places and times in viewer.log. Add `quick` for the first bends only, `trial` for the time trial, ghost and all moods as trial-*.jpg, `drift` to drift through three bends by key with flames, sparks and a start at dusk as drift-*.jpg, `car` for close views of the parked car in every mood as car-*.jpg, `night` for a race under the floodlights as night-*.jpg, or `land` to leave the road by key, meet trees, a shortcut and the lake as land-*.jpg. What would be heard goes to race-sound.wav, trial-sound.wav, drift-sound.wav or land-sound.wav |
| `SereinViewer.exe dx12 alwaysactive racetest car` | The parked car from close up as car-*.jpg, and the foot of a rear tyre in every weather as foot-*.jpg. Add `momiji` for the other circuit. |
| `SereinViewer.exe dx12 alwaysactive racetest dust` | What the tyres lift from the road, the shoulder and the meadow, as dust-*.jpg. Add `storm` for the spray, `night`, or `momiji` for the leaves. |
| `SereinViewer.exe dx12 alwaysactive racetest garage` | The garage, the picture of the circuit and the grid, as garage-*.jpg. |
| `SereinViewer.exe dx12 alwaysactive racetest replay` | Drives a race by itself, plays its recording and compares every car with where it was, looks through each camera, saves five seconds as replay-test.mp4 and deletes the recording. Pictures as replay-*.jpg. Add `quick` for the first part of a race only, `trial` for a time trial, or `momiji`. With `keep` the recording stays, and `racetest tape` then shows it from the other circuit. |
| `SereinViewer.exe dx12 alwaysactive racetest travel` | Chooses the other circuit in the garage and starts the game again with the same menu, as travel-*.jpg. |
| `SereinViewer.exe dx12 alwaysactive racetest pace` | Time per picture at twelve moments of the same race, in viewer.log. Add `stills` for a picture of each moment as pace-*.jpg, which shows the same instant in every version, `profile` for the timings of the engine, `cost` to leave out one part of the scene after the other, `brief` for every third moment, or `full` for the whole race in real time with every picture in pace.csv (`full brief` ends six seconds after the start) |
| `SereinViewer.exe dx12 alwaysactive film` | Records film.mp4, 1080p at 60 pictures a second with sound: a computer-driven race of one lap through all six moods, every camera and views of the land. Takes several minutes. Add `draft` for ten pictures a second as film-draft.mp4, or `patch` to take only the shots numbered in film-shots.txt, which `python -B Tools/film_join.py` then puts into film.mp4. `film cover` takes the still pictures listed in cover.txt, without the display. Needs ffmpeg on the PATH |
| `SereinViewer.exe dx12 alwaysactive pages` | Works through the Escape page, the race menu and the settings with made-up keys and clicks, as page-*.jpg with results in viewer.log, and leaves through QUIT GAME |
| `SereinViewer.exe dx12 alwaysactive shots` | One shot-*.jpg for each line of Build/shots.txt: name, eye x y z, target x y z. Add `faces` to write faces.bin for Tools/overlaps.py |
| `SereinViewer.exe dx12 alwaysactive review` | 10 landscape and village JPGs |
| `SereinViewer.exe dx12 alwaysactive verify` | Camera and debug view smoke test |

The benchmark ignores initial pipeline compilation and discards 150 warmup frames. The timer measures wall time between completed application iterations, including presentation and CPU work. The fixed-distance lap includes the first sample at or past the finish. The normal tour uses elapsed frame time capped at 80 ms per update. Both test modes temporarily size only their own window. Check the logged dimensions before interpreting the results.

From the project root run `python -B Tools/lap_report.py Build/lap.csv` or `python -B Tools/lap_report.py Build/tour.csv`. Run `python -B Tools/validate_scenery.py` for the extra landmark and path checks. The checks sample terrain and design envelopes. `python -B Tools/overlaps.py` lists faces that share a plane and would flicker, after a run with `shots faces`.

The project uses [Poly Haven scans](Assets/Serein/README.md) and the meshoptimizer library already bundled with Wicked Engine. No separate asset account is required.

CC0 sources from Poly Haven
- Skies: [Kloofendal 48d Partly Cloudy](https://polyhaven.com/a/kloofendal_48d_partly_cloudy_puresky), [Kloofendal 28d Misty](https://polyhaven.com/a/kloofendal_28d_misty_puresky), [Table Mountain 2](https://polyhaven.com/a/table_mountain_2_puresky), [Mud Road](https://polyhaven.com/a/mud_road_puresky), [Belfast Sunset](https://polyhaven.com/a/belfast_sunset_puresky) and [Qwantani Moonrise](https://polyhaven.com/a/qwantani_moonrise_puresky), all Pure Sky HDRs.
- [Asphalt 02](https://polyhaven.com/a/asphalt_02) 1K diffuse, normal GL and ARM.

Tools, furniture, planters and parked cars are [Poly Haven models](Assets/Props/README.md), spectators, mechanics and guests are made from [MakeHuman](Assets/People/README.md). Both are CC0.

Maple, birch and beech leaves are cut from [ambientCG scans](Assets/Leaves/README.md), also CC0. Tree sway follows the frequencies measured by Moore and Maguire (2004), Natural sway frequencies and damping ratios of trees, Trees 18.

## Surface preview

F4 moves to the shore at 6 m/s. Home restores the aerial view and 90 m/s. Verification saves shore.jpg after the camera reset check. Wait for first-run shader compilation before comparing views.

The four 2K diffuse and OpenGL normal pairs in Assets/Surfaces are CC0 assets from [Poly Haven](https://polyhaven.com/license).

- [Rock Face 03](https://polyhaven.com/a/rock_face_03)
- [Aerial Grass Rock](https://polyhaven.com/a/aerial_grass_rock)
- [Gravelly Sand](https://polyhaven.com/a/gravelly_sand)
- [Snow 02](https://polyhaven.com/a/snow_02)

The 12 km backdrop is visual scenery outside the 5 km primary grid. It is generated from the source relief and does not represent surveyed terrain.

## Phase 2.5

Double-click run.cmd to start the existing Release build. After changing source files, run build.cmd before run.cmd. First launch may recompile shaders. F4 selects the shore, Home returns to the overview, F1 hides the HUD and Esc exits.

Tools/pack.py packs the corresponding Poly Haven 2K displacement and ARM maps from the four sources above with the existing color and normal maps. No runtime network access is needed. Height affects layer transitions, not geometry. Offline shader checks use DXC HLSL 2021 and ps_6_6.

Phase 2.5.4 uses Build/Land.tri. Run python -B Tools/validate_mesh.py after rebuilding to test winding, shared edges and peak. Hold either mouse button and move to look, F4 visits the shore, F2 toggles wireframe. Raw relative mouse input supports continuous yaw.
Phase 2.5.5 starts with volumetric clouds and automatic exposure enabled. F5 toggles clouds and their shadows. F6 switches between automatic and fixed exposure. F1 toggles the status display.
Phase 2.6 adds procedural conifers across the main terrain and a grass test patch within 155 m of the F4 shore. F7 toggles vegetation visibility. Compare FPS from a fixed camera after shader compilation. Trees cast shadows, grass only receives them.
Phase 2.6.1 replaces the shoreline-only grass test. Meadows stream across eligible terrain on the 5 km map. Close fir branches load progressively after teleporting. Grass is modelled blade by blade to 330 m from the camera. Each blade fades at a distance of its own, and so does each tree. Run python -B Tools/validate_plants.py after building. Keep the Build data files alongside the matching executable.

Phase 2.7 starts at (96, 50, -67). F8 returns to this view, Home retains the panorama and F4 selects the shore. See Assets/Vegetation/README.md for the foliage sources.

Reference tile widths from Poly Haven in metres are asphalt_02 3, rock_face_03 2.7, aerial_grass_rock 15, gravelly_sand 2.5, snow_02 2. Stochastic projection varies scale per tile. Run python -B Tools/measure_vehicle.py to measure the local GLB. The circuit uses a 12 m paved width and a 1.55 m touring camera.
The landscape pass uses shrubs and ferns built from leafy sprays, with wind. F9 toggles meadow, loose stones and shrubs, F10 toggles woodland and orchards. Real-world references for layout only are Bönigen–Iseltwald, Spiez, Habkern and Brienz on interlaken.swiss. No reference photographs are shipped.
