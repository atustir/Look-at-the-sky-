# Look at the Sky - Detail (findings, risks, what's verified)

VERIFIED = actually run/compiled in this session. UNVERIFIED = not checked on a device
(no Android NDK / no device available in this environment).

## VERIFIED
- `Config.h`/`Config.cpp`/`config_generator.cpp` compiled host-side with g++ 13 -std=c++20
  against the real cloned SDK (github.com/LiteLDev/preloader-android, main) and real
  nlohmann/json v3.11.3, boost.pfr boost-1.88.0, magic_enum v0.9.7 - exit 0, no errors.
  `config_generator` was then actually run and produced a correct `config.json` and
  `config.schema.json` (all 10 fields, correct defaults/min/max/description, `skyMode`
  min/max 0-10). Same pattern as Look At My CPS's Config (which hit a real bug here before -
  this one already has the required `version` field).
- `SkyMod.cpp`, `Renderer.cpp`, `main.cpp` passed `g++ -fsyntax-only` against the same real
  SDK headers plus the real Khronos GLES2/EGL headers (github.com/KhronosGroup/OpenGL-Registry,
  github.com/KhronosGroup/EGL-Registry) and a 2-line `jni.h`/`android/log.h` stub (only
  `JavaVM` and `__android_log_print`/`ANDROID_LOG_*`, nothing else faked). This confirms
  every `pl::mod`/`pl::config`/`pl::modmenu`/`pl::memory` call used here matches the real
  SDK's actual signatures (`ModuleBuilder` chain, `ConfigSchemaBuilder`/`ConfigNodeV2`/
  `ConfigControlTypeV2`/`ConfigChoiceStyleV2`/`ConfigOptionV2`, `setConfigSchemaJson`,
  `pl::memory::hook`, `ll::mod::NativeMod`), and that the GLES2 calls match real signatures.
  This is NOT a full compile (no Android NDK here) and NOT a link/run test.
- `libminecraftpe.so` the user uploaded this session: ELF64 ARM AArch64, stripped, internal
  version string "1.26.70.03_RC2", GNU build-id `c49cfa3...8a7` - links `libGLESv2.so` and
  `libEGL.so` directly (`readelf -d`), confirming the game really does use GLES2 and really
  does import `eglSwapBuffers`, which is what the hook in `Renderer.cpp` targets.
- `nm -D` on that .so: ~94k dynamic symbols, but every single one is from statically-linked
  third-party libs (OpenSSL/libyuv/etc. with default visibility) - a grep for `sky`/`fog`/
  `particle` returned ZERO hits. Mojang's own C++ classes are fully hidden/stripped. This is
  WHY the overlay hooks the public `eglSwapBuffers` ABI instead of any Mojang class/offset:
  there is nothing from Mojang's own code to safely hook here without real disassembly
  (IDA/Ghidra) on a real device, which this environment cannot do.

## UNVERIFIED - test on device before trusting this
- The `eglSwapBuffers` hook itself: whether `pl::memory::hook` installs cleanly on this
  hook target, whether the detour actually fires every frame, and whether drawing extra
  GLES2 geometry there is safe (no crash, no corrupting the game's next-frame GL state)
  has NEVER been tried on a device. This is a DIFFERENT mechanism from every other mod in
  this user's Drive (those hook `android_app_swap_input_buffers` for input injection, or
  reflection for an Activity reference for a WebView overlay - the latter is the SAME
  blocked bug category as [[ingame-browser-mod]], which has been broken for days). Hooking
  a public EGL/GLES function to draw an overlay is the standard technique real Android
  cheat-client overlays use, but it is new to THIS user's mods, so treat it as the
  single biggest risk in this project.
- It is a SCREEN-SPACE overlay, not a 3D sky replacement: the gradient+pattern is drawn as
  a flat quad confined to the upper ~65% of the screen (fading out below), so it will also
  tint HUD elements in that band (chat, coordinates overlay, etc. if visible there) and does
  not have real depth/parallax. Good enough for a first look, not a true engine-level sky.
- The 11 shader patterns (GLSL ES 1.00, in `Renderer.cpp`'s `kSkyFS`) are a first-pass best
  guess at each mode's "feel" (noise/ribbons/rings/rays/hex-grid etc.) - not tuned against
  the reference screenshots on an actual screen. Expect to want to retune constants
  (frequencies, speeds, thresholds) once it's visible on device.
- Star settings: `starSize`/`starTrailLength`/`starSpeed` ranges (0.3-3.0, 2-30, 0.1-5.0)
  and the drift/retarget timing (2-5s) in `Renderer.cpp::drawStars` are guesses, not tuned.
- ModMenu `ConfigControlTypeV2::Color` and `::Choice` + `ConfigChoiceStyleV2::Dropdown`
  (used for the 2 sky colors, 2 star colors, and the sky-mode picker) are NOT used by any
  of this user's other mods (those only use the older `ConfigType::Toggle/SliderInt/Text/
  Keybind` via `ModuleBuilder.config(...)`, which IS proven on-device in Look At My CPS).
  `setConfigSchemaJson` is a real, exported SDK function (confirmed in
  `preloader-android/src/pl/runtime/ModMenuBridge.cpp`) that requires `registerModule()`
  to have run first for the same module id - that ordering is what `SkyMod::enable()` does -
  but whether the Color picker / Dropdown actually render and send back the value format
  this mod expects (`#RRGGBB` or `#RRGGBBAA` hex strings) has not been confirmed on device.
  If colors don't apply: log a raw value from `onConfigChanged` and check it's really hex.
- No GL perf test: the fragment shader runs the full if/else pattern chain per pixel over
  roughly the upper 65% of the screen every frame. Untested on an actual mobile GPU.
- `main` branch of preloader-android was used (same branch the user's existing repos use),
  not a pinned commit/tag - if that branch changes the `pl::modmenu`/`pl::config` API
  before this is built, the build could break the same way Config.cpp broke before for
  Look At My CPS. If the build fails, check what changed in that repo first.

## If it builds but nothing draws
1. Check Levi Launcher's log for this mod (tag/logger name = whatever
   `ll::mod::NativeMod::getLogger()` uses internally for this MOD_ID - not confirmed) for
   "eglSwapBuffers hooked" vs "hook not installed" (both logged in `SkyMod::load()`).
2. If "not installed": `dlopen("libEGL.so", ...)` or `dlsym(..., "eglSwapBuffers")` failed,
   or `pl::memory::hook` itself failed - get the device logcat around mod load.
3. If "hooked" but still nothing visible: the detour may be firing but drawing is failing
   silently (shader compile/link failure - `ensureGLObjects()` returns false permanently in
   that case) or the overlay is being drawn then immediately overwritten/cleared by the
   game afterward. Add a `glGetError()` check in `ensureGLObjects()`/`drawSky` if this
   happens; not added yet, to keep the first version small.
