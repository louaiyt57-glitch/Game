# Breaker Run

Pixel arcade flight game for Android, written in C++17 (NativeActivity, OpenGL ES 2, OpenSL ES). This is the only version.

## Get the APK
Every push to `main` that touches `native/` builds a debug APK and updates the release **Breaker Run - latest build** (tag `native-latest`, file `BreakerRun-native.apk`). Install it on the phone (allow unknown sources).
To build by hand: `cd native && gradle assembleDebug`.

## Layout
```
native/                  Gradle + NDK project (app/src/main/cpp is the whole game)
tools/glstub/            stub GL/EGL headers for desktop checks
tools/shot_land.cpp      headless renderer: scenic shots of every map, stress flights
tools/shot_ui.cpp, shot_mission.cpp, shot_fx.cpp   menu/settings screenshots, mission fast-forward, explosions + audio sanity
tools/shot.cpp, shot2.cpp, smoke.cpp, freetest.cpp   older desktop test harnesses
tools/gen_data.js, gen_font.py   generators for data.inc and font.inc
.github/workflows/       CI (syntax check + APK + release)
CHANGELOG.md             what changed and which commit to roll back to
```

## Code map (`native/app/src/main/cpp`)
Single translation unit: `game.cpp` includes the modules below.

| Area | Files |
| --- | --- |
| Core | `base.inc` math/RNG, `gfx.inc` shaders, shadow map, FBOs, 2D/text, `fx.inc` particles/post, `audio.inc` synth audio, `api.inc` platform entry |
| World | `world.inc` maps, lighting, targets, `terrain.inc` heightfield clipmap + water, `land.inc` map layouts, `flora.inc` trees/rocks/bushes |
| Gameplay | `play.inc` physics, damage, camera, scene render, `enemy.inc` jets/drones/tanks, `mission.inc` strike/defend/escort/race sectors, `boss.inc` + `bossai.inc` bosses, `planes.inc` + `parts.inc` airframes and workshop parts |
| UI | `ui.inc` HUD, menus, settings, touch, `radar.inc` minimap (tap = zoom) |
| Data | `data.inc` imported tree meshes (generated), `font.inc` pixel font (generated) |

## Checking a change without a phone
```
g++ -std=c++17 -fsyntax-only -w -I tools/glstub -I native/app/src/main/cpp native/app/src/main/cpp/game.cpp
g++ -std=c++17 -O1 -w -I tools/glstub -I native/app/src/main/cpp tools/shot_land.cpp -o shot_land \
    /lib/x86_64-linux-gnu/libEGL.so.1 /lib/x86_64-linux-gnu/libGLESv2.so.2
EGL_PLATFORM=surfaceless LIBGL_ALWAYS_SOFTWARE=1 ./shot_land shots out_dir      # screenshots
EGL_PLATFORM=surfaceless LIBGL_ALWAYS_SOFTWARE=1 ./shot_land stress out_dir     # random-input stress flights
```
This runs on the CPU (Mesa), so it checks correctness, not phone speed.

## Credits
- Imported tree meshes in `data.inc`: Jean Charpentier "LowPoly Pack" (Beerware) and a Low Poly Spring Trees pack; buildings from the first versions: Quaternius "Downtown City MegaKit" (CC0).
- Silkscreen / Press Start 2P fonts (OFL, licence texts in `licenses/`).
