# Look at the Sky

Levi Launcher mod for Minecraft Bedrock (Android). Animated 2-color sky overlay with 11
selectable looks, plus an optional floating-star particle effect with its own 2 colors,
size, trail length and speed. Everything is configured from the Levi Launcher mod menu -
no custom UI.

- Author: ATUSTIR | Moss lover
- Description: self explanatory

## Build
GitHub Actions (`.github/workflows/build.yml`) builds this on every push to `main` and on
tags `v*`, and uploads `LookAtTheSky.levipack` as a workflow artifact (and as a release
asset for tags). See `Information.md` / `Detail.md` for status and open items.

## Credits
- Visual inspiration for 4 of the 11 sky looks (Crystal Web, Liquid Marble, Storm Fracture,
  Ember Nebula): screenshots of Lucent Client, Sober Client and Glass Client shared by the
  mod's author.
- Built on [preloader-android](https://github.com/LiteLDev/preloader-android) (LiteLDev),
  the official LeviLauncher Android mod SDK.
- Uses [nlohmann/json](https://github.com/nlohmann/json), [boost.pfr](https://github.com/boostorg/pfr),
  [magic_enum](https://github.com/Neargye/magic_enum) and [{fmt}](https://github.com/fmtlib/fmt).
