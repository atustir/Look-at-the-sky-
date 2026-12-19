# Look at the Sky - Information

Levi Launcher native mod (Minecraft Bedrock Android). MOD_ID `look_at_the_sky`, library
`LookAtTheSky` (`libLookAtTheSky.so`), menu module id `look_at_the_sky.main`.

## What it does
- Sky: 2 user colors (main + fade), 11 selectable "sky mode" looks (dropdown in the mod
  menu). Each mode is a procedural shader pattern over a color1->color2 vertical gradient:
  0 Crystal Web, 1 Liquid Marble, 2 Storm Fracture, 3 Ember Nebula, 4 Aurora Veil,
  5 Dusk Horizon, 6 Void Abyss, 7 Blood Moon, 8 Solar Flare, 9 Prism Shard, 10 Hex Barrier.
- Floating stars (toggle, no keybind): random-drifting star sprites with a fading trail;
  own 2 colors (core/trail), size, trail length and speed, all sliders/colors in the menu.
- UI safe zone (top/bottom sliders) + Depth-aware sky (experimental toggle): added in v0.2.0
  to address the reported "sky draws over the HUD" bug - see Detail.md for why it happens
  and why these two are tunable in the menu instead of one fixed value.
- v0.2.0 also gave every one of the 11 sky modes continuous motion (2 of them, Dusk Horizon
  and Hex Barrier, previously had none) plus a shared subtle brightness shimmer.
- All settings live in the standard Levi Launcher mod menu via `pl::modmenu` - no custom UI.

## How it draws (important - read Detail.md)
This hooks `eglSwapBuffers` (via `pl::memory::hook`, same mechanism as the user's other
mods) and draws the overlay with plain GLES2 calls right before the real swap. It does NOT
touch any Mojang/libminecraftpe class - it only depends on the public EGL/GLES ABI, so it
does not need per-game-version signatures. This also means it is a screen-space overlay,
not a true 3D sky replacement - see Detail.md for what that implies.

## Repo files (flat, like the user's other mods)
main.cpp, Config.h, Config.cpp, config_generator.cpp, SkyMod.h, SkyMod.cpp, Renderer.h,
Renderer.cpp, CMakeLists.txt, manifest.json.in, icon.png, README.md, Information.md,
Detail.md, .github/workflows/build.yml.

## Build
Push to GitHub (main branch or a `v*` tag) - Actions installs NDK 28.2.13676358 + Android
API 28, builds arm64-v8a, and uploads `LookAtTheSky.levipack` as a workflow artifact (also
as a release asset for tags). No local Android build was done for this mod (sandboxed dev
environment has no NDK/dl.google.com access) - see Detail.md for what WAS verified locally.
