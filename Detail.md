# Look at the Sky - Detail (findings, risks, what's verified)

VERIFIED = actually run/compiled in this session. UNVERIFIED = not checked on a device
(no Android NDK / no device available in this environment).

## v0.2.0 changes (bug report: "sky draws over the UI, not the sky")
Root cause (confirmed by re-reading v0.1.0's own `drawSky`, not just suspected): the overlay
is the very LAST thing drawn before `eglSwapBuffers` - after the 3D world AND the HUD are
already composited into the frame. v0.1.0's alpha mask only faded out near the very bottom
(`smoothstep(0.0, 0.35, uv.y)`), so the full-alpha region covered the upper ~65% of the
screen - exactly where the top HUD icon row / notifications / FPS+position text sit in the
user's screenshots (Déesse UI + BedrockTools). Being drawn last, the overlay painted over
those pixels with no way to tell "HUD" from "empty sky" apart, because this hook has no
access to Mojang's actual render passes (see the stripped-binary finding below - still true).
Two independent mitigations were added, both configurable at runtime (no rebuild needed to
retune or disable):
- **UI safe zone (top/bottom)**: `uSafeTop`/`uSafeBottom` sliders in the shader's alpha mask,
  replacing the old hardcoded 0.35. Default top 0.12 fades the overlay out over the top 12%
  of the screen (where the icon row sits in the reference screenshots); bottom stays 0.35
  (unchanged behavior, now just tunable). Raise "top" if it still paints over the HUD bar;
  lower it to get sky closer to the top if the user's HUD pack sits lower/doesn't use that
  area. This is a guaranteed, deterministic fix for whatever is actually in that band -
  it can't "fail" the way a depth test can, it just trims screen rows.
- **Depth-aware sky (experimental, OFF by default)**: `glEnable(GL_DEPTH_TEST)` +
  `GL_GEQUAL` vs the quad's own far-plane z (1.0), `glDepthMask(GL_FALSE)` so it only reads.
  Pixels where something already wrote depth (world geometry, and HUD IF it writes depth)
  are skipped; true open-sky/background pixels (still at the cleared far value) still get
  the overlay. This is the textbook way real sky-changer overlays avoid painting over
  already-drawn pixels, but it depends on two things this sandbox cannot check: whether the
  framebuffer bound at `eglSwapBuffers` time even has a depth attachment, and whether this
  engine's 2D/HUD pass writes depth at all (if it doesn't, HUD drawn over open sky won't be
  excluded by this test). If toggling it ON makes the sky disappear completely, turn it back
  off - that means no depth attachment at swap time, not a crash. Report back either way,
  it's a one-line change either to keep it or delete it once known.
- **Motion**: every one of the 11 modes now reads `uTime` (modes 5 "Dusk Horizon" and 10
  "Hex Barrier" previously didn't move at all), plus a shared `0.85 + 0.15*sin(...)` shimmer
  multiplied onto every mode's glow so none of them ever look fully static even mid-pulse.
  Enhanced specifically toward the 3 modes with named references (0 Crystal Web, 2 Storm
  Fracture, 3 Ember Nebula - see README credits): dual-octave drifting noise + a traveling
  brightness pulse along the "cracks" for 0 and 2 (closer to the Lucent/Sober/Glass Client
  clips' constantly-shifting energy-in-the-cracks look, instead of one static noise field
  that only flickers on/off), and slow rotation + a breathing flare for 3's nebula swirl.
  Shader logic only - no new uniforms needed for this part, `uTime` already existed.
- New verification this round: the actual GLSL ES 1.00 source (all 4 shader strings, not
  just the surrounding C++) was extracted from `Renderer.cpp` and run through a real
  `glslangValidator` (installed via `apt-get install glslang-tools`, ES 1.00 is its default
  target with no `#version` line) - 0 errors on all 4. Sanity-checked the validator itself
  by feeding it a deliberately broken shader first (it correctly reported 2 errors). This is
  a stronger check than prior sessions had (those only syntax-checked the C++ host code
  around the shader strings, never the GLSL text itself) - still not a real-GPU/real-driver
  run, but catches any GLSL ES syntax/type error, which is the error class most likely to
  silently fail `ensureGLObjects()` and leave the whole overlay never drawing (see "If it
  builds but nothing draws" below, cause 3).

## VERIFIED
- `Config.h`/`Config.cpp`/`config_generator.cpp` compiled host-side with g++ 13 -std=c++20
  against the real cloned SDK (github.com/LiteLDev/preloader-android, main) and real
  nlohmann/json v3.11.3, boost.pfr boost-1.88.0, magic_enum v0.9.7 - exit 0, no errors.
  `config_generator` was then actually run and produced a correct `config.json` and
  `config.schema.json` (now 13 fields after v0.2.0's 3 additions, correct defaults/min/max/
  description, `skyMode` min/max 0-10). Same pattern as Look At My CPS's Config (which hit a
  real bug here before - this one already has the required `version` field).
- v0.2.0: re-ran the same `g++ -fsyntax-only` check (same SDK/headers/stubs, see below) on
  every file touched (`Config.h`, `SkyMod.cpp`, `Renderer.h`, `Renderer.cpp`, `main.cpp`) -
  exit 0, no errors, only the same pre-existing `-Wmissing-field-initializers` notes that
  v0.1.0's own `FieldSchema` designated-initializer style already produced (harmless, not
  new).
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
- It is still a SCREEN-SPACE overlay, not a 3D sky replacement - that part of the
  architecture hasn't changed in v0.2.0, only the symptom was addressed (see "v0.2.0
  changes" above: UI safe zone sliders + experimental depth test). It still has no real
  depth/parallax, and the depth-test mitigation is itself unverified (see above) - don't
  treat this as "fixed", treat it as "mitigated, needs an on-device look to confirm the
  defaults (top 0.12 / bottom 0.35) actually clear this user's specific HUD pack".
- The 11 shader patterns (GLSL ES 1.00, in `Renderer.cpp`'s `kSkyFS`) are still a best guess
  at each mode's "feel" vs. the reference screenshots - v0.2.0 added motion throughout (see
  above) and passed a real GLSL ES validator, but nobody has seen any of the 11 render on an
  actual screen yet. Expect to want to retune constants (frequencies, speeds, thresholds,
  and especially how strong the new traveling-pulse/shimmer effects look in motion vs. a
  single static screenshot) once it's visible on device.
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
