#include "Renderer.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <dlfcn.h>

#include <GLES2/gl2.h>

#include <pl/memory/Hook.hpp>

namespace sky {
namespace {

Renderer *g_self = nullptr;
void *g_origSwap = nullptr;
using SwapFn = unsigned int (*)(void *, void *);

unsigned int detourSwapBuffers(void *dpy, void *surface) {
  if (g_self) {
    try {
      g_self->onFrame(dpy, surface);
    } catch (...) {
    }
  }
  auto orig = reinterpret_cast<SwapFn>(g_origSwap);
  return orig ? orig(dpy, surface) : 1u;
}

std::array<float, 4> unpackColor(std::uint32_t c) {
  return {((c >> 24) & 0xFF) / 255.0f, ((c >> 16) & 0xFF) / 255.0f, ((c >> 8) & 0xFF) / 255.0f,
          (c & 0xFF) / 255.0f};
}

const char *kSkyVS = R"GLSL(
attribute vec2 aPos;
varying vec2 vUV;
void main() {
  vUV = aPos * 0.5 + 0.5;
  // z = far plane (1.0): harmless with depth test off, and what depthAwareSky mode needs
  // (GL_GEQUAL vs the cleared depth buffer) to skip anything already drawn. See Detail.md.
  gl_Position = vec4(aPos, 1.0, 1.0);
}
)GLSL";

// Overlay-only sky: a vertical color1->color2 gradient confined to the upper part of the
// screen (fades out above the hotbar/HUD area), plus a per-mode procedural "glow" layer.
// This is a screen-space filter, not a true 3D sky replacement - see Detail.md.
const char *kSkyFS = R"GLSL(
precision mediump float;
varying vec2 vUV;
uniform vec4 uColor1;
uniform vec4 uColor2;
uniform float uTime;
uniform int uMode;
uniform float uSafeTop;
uniform float uSafeBottom;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float noise(vec2 p) {
  vec2 i = floor(p);
  vec2 f = fract(p);
  float a = hash(i), b = hash(i + vec2(1.0, 0.0)), c = hash(i + vec2(0.0, 1.0)), d = hash(i + vec2(1.0, 1.0));
  vec2 u = f * f * (3.0 - 2.0 * f);
  return mix(a, b, u.x) + (c - a) * u.y * (1.0 - u.x) + (d - b) * u.x * u.y;
}

void main() {
  vec2 uv = vUV;
  // Fades out near the top (HUD icon row / notifications) and bottom (hotbar) instead of a
  // single hardcoded 0.35 cutoff - tunable per UI pack from the mod menu. See Detail.md.
  float topEdge = clamp(1.0 - uSafeTop, 0.0, 0.999);
  float botEdge = max(uSafeBottom, 0.001);
  float band = smoothstep(0.0, botEdge, uv.y) * (1.0 - smoothstep(topEdge, 1.0, uv.y));
  if (band <= 0.001) discard;

  float grad = clamp(uv.y * 1.1, 0.0, 1.0);
  vec3 base = mix(uColor2.rgb, uColor1.rgb, grad);
  float glow = 0.0;

  if (uMode == 0) {
    vec2 p1 = uv * 9.0 + vec2(uTime * 0.04, uTime * 0.02);
    vec2 p2 = uv * 13.0 - vec2(uTime * 0.03, uTime * 0.05);
    float web = max(noise(p1), noise(p2) * 0.9);
    float travel = 0.6 + 0.4 * sin(uTime * 1.3 + uv.x * 6.0 + uv.y * 4.0);
    glow = smoothstep(0.9, 1.0, web) * travel;
  } else if (uMode == 1) {
    vec2 w = uv * 3.0 + vec2(sin(uTime * 0.15), cos(uTime * 0.12)) * 1.5;
    glow = smoothstep(0.4, 0.6, noise(w * 2.0)) * 0.5;
  } else if (uMode == 2) {
    vec2 pos = uv * 7.0 + vec2(sin(uTime * 0.25) * 0.8, uTime * 1.6);
    float crack = smoothstep(0.96, 1.0, noise(pos));
    float flicker = step(0.7, fract(uTime * 0.9 + hash(floor(uv * 7.0)) * 3.0));
    glow = crack * flicker;
  } else if (uMode == 3) {
    float ang = uTime * 0.05;
    vec2 rot = vec2(uv.x * cos(ang) - uv.y * sin(ang), uv.x * sin(ang) + uv.y * cos(ang));
    float cloud = noise(rot * 2.5 - uTime * 0.07) * 0.4;
    float spark = step(0.995, hash(floor(uv * 60.0) + floor(uTime * 2.0)));
    float flare = 0.5 + 0.5 * sin(uTime * 0.6);
    glow = cloud * (0.8 + 0.4 * flare) + spark;
  } else if (uMode == 4) {
    float ribbon = sin(uv.x * 8.0 + uTime * 0.8 + sin(uv.x * 3.0) * 2.0) * 0.5 + 0.5;
    glow = smoothstep(0.75, 0.95, ribbon) * smoothstep(0.1, 0.9, uv.y);
  } else if (uMode == 5) {
    float wobble = sin(uv.x * 4.0 + uTime * 0.35) * 0.03;
    float pulse = 0.65 + 0.35 * sin(uTime * 0.7);
    glow = smoothstep(0.35, 0.0, abs(uv.y - 0.18 - wobble)) * pulse;
  } else if (uMode == 6) {
    vec2 c = uv - vec2(0.5, 0.45);
    float rings = sin(length(c) * 22.0 - uTime * 1.2);
    glow = smoothstep(0.85, 1.0, rings) * (1.0 - smoothstep(0.0, 0.6, length(c)));
  } else if (uMode == 7) {
    vec2 c = uv - vec2(0.5, 0.55);
    float moon = 1.0 - smoothstep(0.1, 0.14, length(c));
    float ember = step(0.996, hash(floor(uv * 80.0) - floor(uTime * 0.8)));
    glow = moon * 0.9 + ember * 0.6;
  } else if (uMode == 8) {
    vec2 c = uv - vec2(0.5, 0.6);
    float ang = atan(c.y, c.x);
    float rays = pow(abs(sin(ang * 6.0 + uTime * 0.3)), 3.0);
    float sunDisc = 1.0 - smoothstep(0.07, 0.11, length(c));
    glow = rays * smoothstep(0.5, 0.0, length(c)) + sunDisc;
  } else if (uMode == 9) {
    vec2 g = uv * 10.0;
    float tri = abs(fract(g.x + g.y * 0.5 + uTime * 0.06) - 0.5) + abs(fract(g.x * 0.5 - g.y + uTime * 0.06) - 0.5);
    glow = smoothstep(0.08, 0.0, abs(tri - 0.5));
  } else {
    vec2 g = uv * 10.0 + vec2(uTime * 0.1, sin(uTime * 0.2) * 0.4);
    vec2 r = vec2(1.0, 1.732);
    vec2 h = r * 0.5;
    vec2 a = mod(g, r) - h;
    vec2 b = mod(g - h, r) - h;
    vec2 gv = dot(a, a) < dot(b, b) ? a : b;
    float d = 0.5 - max(abs(gv.x) * 0.866 + abs(gv.y) * 0.5, abs(gv.y));
    float edge = smoothstep(0.06, 0.0, abs(d));
    float cellPulse = 0.5 + 0.5 * sin(uTime * 1.4 + hash(floor(g)) * 6.2831853);
    glow = edge * (0.6 + 0.4 * cellPulse);
  }

  // Shared shimmer so every mode breathes a little, even ones whose own pattern is static.
  glow *= 0.85 + 0.15 * sin(uTime * 0.9 + uv.x * 2.0);

  vec3 col = base + glow * mix(uColor1.rgb, uColor2.rgb, 0.5) * 0.7;
  float alpha = band * clamp(0.55 + glow * 0.3, 0.0, 0.85);
  gl_FragColor = vec4(col, alpha);
}
)GLSL";

const char *kDotVS = R"GLSL(
attribute vec2 aPos;
attribute vec4 aColor;
varying vec4 vColor;
void main() {
  vColor = aColor;
  gl_Position = vec4(aPos, 0.0, 1.0);
}
)GLSL";

const char *kDotFS = R"GLSL(
precision mediump float;
varying vec4 vColor;
void main() { gl_FragColor = vColor; }
)GLSL";

}  // namespace

bool Renderer::install() {
  if (mHookTried) return mHooked;
  mHookTried = true;
  void *h = dlopen("libEGL.so", RTLD_NOW | RTLD_NOLOAD);
  if (!h) h = dlopen("libEGL.so", RTLD_NOW);
  if (!h) return false;
  void *target = dlsym(h, "eglSwapBuffers");
  if (!target) return false;
  g_self = this;
  const int rc = pl::memory::hook(target, reinterpret_cast<void *>(&detourSwapBuffers), &g_origSwap,
                                  pl::memory::HookPriority::Normal);
  mHooked = (rc == 0 && g_origSwap != nullptr);
  return mHooked;
}

unsigned Renderer::compileProgram(const char *vsSrc, const char *fsSrc) {
  auto compile = [](GLenum type, const char *src) -> GLuint {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
      glDeleteShader(s);
      return 0;
    }
    return s;
  };
  const GLuint vs = compile(GL_VERTEX_SHADER, vsSrc);
  const GLuint fs = compile(GL_FRAGMENT_SHADER, fsSrc);
  if (!vs || !fs) {
    if (vs) glDeleteShader(vs);
    if (fs) glDeleteShader(fs);
    return 0;
  }
  const GLuint prog = glCreateProgram();
  glAttachShader(prog, vs);
  glAttachShader(prog, fs);
  glLinkProgram(prog);
  glDeleteShader(vs);
  glDeleteShader(fs);
  GLint linked = 0;
  glGetProgramiv(prog, GL_LINK_STATUS, &linked);
  if (!linked) {
    glDeleteProgram(prog);
    return 0;
  }
  return prog;
}

bool Renderer::ensureGLObjects() {
  if (mGLReady) return true;
  mSkyProgram = compileProgram(kSkyVS, kSkyFS);
  mDotProgram = compileProgram(kDotVS, kDotFS);
  if (!mSkyProgram || !mDotProgram) return false;

  GLuint vbo1 = 0, vbo2 = 0;
  glGenBuffers(1, &vbo1);
  glGenBuffers(1, &vbo2);
  mSkyVBO = vbo1;
  mDotVBO = vbo2;

  mSkyAPos = glGetAttribLocation(mSkyProgram, "aPos");
  mSkyUColor1 = glGetUniformLocation(mSkyProgram, "uColor1");
  mSkyUColor2 = glGetUniformLocation(mSkyProgram, "uColor2");
  mSkyUTime = glGetUniformLocation(mSkyProgram, "uTime");
  mSkyUMode = glGetUniformLocation(mSkyProgram, "uMode");
  mSkyUSafeTop = glGetUniformLocation(mSkyProgram, "uSafeTop");
  mSkyUSafeBottom = glGetUniformLocation(mSkyProgram, "uSafeBottom");
  mDotAPos = glGetAttribLocation(mDotProgram, "aPos");
  mDotAColor = glGetAttribLocation(mDotProgram, "aColor");

  mStars.resize(40);
  for (auto &s : mStars) respawnStar(s, mRng);
  mGLReady = true;
  return true;
}

void Renderer::respawnStar(Star &s, std::mt19937 &rng) {
  std::uniform_real_distribution<float> ux(-1.0f, 1.0f), uy(-0.2f, 1.0f), uang(0.0f, 6.2831853f);
  s.x = ux(rng);
  s.y = uy(rng);
  const float a = uang(rng);
  s.vx = std::cos(a) * 0.05f;
  s.vy = std::sin(a) * 0.05f;
  s.retargetAt = 0.0;
  s.trail.clear();
}

void Renderer::drawSky(int, int, double t) {
  glUseProgram(mSkyProgram);
  static const float kQuad[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
  glBindBuffer(GL_ARRAY_BUFFER, mSkyVBO);
  glBufferData(GL_ARRAY_BUFFER, sizeof(kQuad), kQuad, GL_DYNAMIC_DRAW);
  if (mSkyAPos >= 0) {
    glEnableVertexAttribArray(static_cast<GLuint>(mSkyAPos));
    glVertexAttribPointer(static_cast<GLuint>(mSkyAPos), 2, GL_FLOAT, GL_FALSE, 0, nullptr);
  }

  const auto c1 = unpackColor(mState.skyColor1.load());
  const auto c2 = unpackColor(mState.skyColor2.load());
  if (mSkyUColor1 >= 0) glUniform4f(mSkyUColor1, c1[0], c1[1], c1[2], c1[3]);
  if (mSkyUColor2 >= 0) glUniform4f(mSkyUColor2, c2[0], c2[1], c2[2], c2[3]);
  if (mSkyUTime >= 0) glUniform1f(mSkyUTime, static_cast<float>(t));
  if (mSkyUMode >= 0) glUniform1i(mSkyUMode, mState.skyMode.load());
  if (mSkyUSafeTop >= 0) glUniform1f(mSkyUSafeTop, mState.uiSafeTop.load());
  if (mSkyUSafeBottom >= 0) glUniform1f(mSkyUSafeBottom, mState.uiSafeBottom.load());

  // Experimental: GL_GEQUAL vs the quad's own z=1.0 means the overlay only draws where the
  // depth buffer still holds the cleared far value, i.e. nothing already wrote depth there.
  // onFrame() always enters with depth test off, so this is self-contained: turn it on only
  // for this draw, then leave it exactly as found. Unverified on device - see Detail.md.
  const bool depthAware = mState.depthAwareSky.load();
  if (depthAware) {
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_GEQUAL);
    glDepthMask(GL_FALSE);
  }

  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  if (mSkyAPos >= 0) glDisableVertexAttribArray(static_cast<GLuint>(mSkyAPos));

  if (depthAware) {
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);
    glDisable(GL_DEPTH_TEST);
  }
}

void Renderer::drawStars(int vpW, int vpH, double now, double dt) {
  const float speed = mState.starSpeed.load();
  const float size = mState.starSize.load();
  const int trailLen = std::max(2, mState.starTrailLength.load());
  const float aspect = vpH > 0 ? static_cast<float>(vpW) / static_cast<float>(vpH) : 1.0f;

  std::uniform_real_distribution<float> uang(0.0f, 6.2831853f);
  std::uniform_real_distribution<double> udelay(2.0, 5.0);
  const auto c1 = unpackColor(mState.starColor1.load());
  const auto c2 = unpackColor(mState.starColor2.load());

  mDotVerts.clear();
  for (auto &s : mStars) {
    if (now >= s.retargetAt) {
      const float a = uang(mRng);
      s.vx = std::cos(a) * 0.05f;
      s.vy = std::sin(a) * 0.05f;
      s.retargetAt = now + udelay(mRng);
    }
    s.x += s.vx * speed * static_cast<float>(dt);
    s.y += s.vy * speed * static_cast<float>(dt);
    if (s.x < -1.1f || s.x > 1.1f || s.y < -0.3f || s.y > 1.1f) respawnStar(s, mRng);

    s.trail.insert(s.trail.begin(), std::array<float, 2>{s.x, s.y});
    if (static_cast<int>(s.trail.size()) > trailLen) s.trail.resize(static_cast<std::size_t>(trailLen));

    const float baseR = 0.012f * size;
    for (std::size_t i = 0; i < s.trail.size(); ++i) {
      const float age = static_cast<float>(i) / static_cast<float>(std::max<std::size_t>(1, s.trail.size() - 1));
      const float r = baseR * (1.0f - age * 0.8f);
      const float alpha = (1.0f - age) * (i == 0 ? 1.0f : 0.6f);
      const float cr = c1[0] * (1.0f - age) + c2[0] * age;
      const float cg = c1[1] * (1.0f - age) + c2[1] * age;
      const float cb = c1[2] * (1.0f - age) + c2[2] * age;
      const float cx = s.trail[i][0], cy = s.trail[i][1];
      const float rx = r, ry = r * aspect;
      const std::array<std::array<float, 2>, 6> quad = {{{cx - rx, cy - ry},
                                                          {cx + rx, cy - ry},
                                                          {cx - rx, cy + ry},
                                                          {cx + rx, cy - ry},
                                                          {cx + rx, cy + ry},
                                                          {cx - rx, cy + ry}}};
      for (const auto &p : quad) mDotVerts.push_back({p[0], p[1], cr, cg, cb, alpha});
    }
  }
  if (mDotVerts.empty()) return;

  glUseProgram(mDotProgram);
  glBindBuffer(GL_ARRAY_BUFFER, mDotVBO);
  glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(mDotVerts.size() * sizeof(Vertex)), mDotVerts.data(),
              GL_DYNAMIC_DRAW);
  if (mDotAPos >= 0) {
    glEnableVertexAttribArray(static_cast<GLuint>(mDotAPos));
    glVertexAttribPointer(static_cast<GLuint>(mDotAPos), 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<void *>(offsetof(Vertex, x)));
  }
  if (mDotAColor >= 0) {
    glEnableVertexAttribArray(static_cast<GLuint>(mDotAColor));
    glVertexAttribPointer(static_cast<GLuint>(mDotAColor), 4, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<void *>(offsetof(Vertex, r)));
  }
  glBlendFunc(GL_SRC_ALPHA, GL_ONE);
  glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(mDotVerts.size()));
  if (mDotAPos >= 0) glDisableVertexAttribArray(static_cast<GLuint>(mDotAPos));
  if (mDotAColor >= 0) glDisableVertexAttribArray(static_cast<GLuint>(mDotAColor));
}

void Renderer::onFrame(void *, void *) {
  if (!mState.enabled.load()) return;
  if (!mState.skyEnabled.load() && !mState.starEnabled.load()) return;
  if (!ensureGLObjects()) return;

  GLint vp[4] = {0, 0, 0, 0};
  glGetIntegerv(GL_VIEWPORT, vp);
  const int vpW = vp[2], vpH = vp[3];
  if (vpW <= 0 || vpH <= 0) return;

  const auto now = std::chrono::steady_clock::now();
  if (mLastFrame.time_since_epoch().count() == 0) {
    mStart = now;
    mLastFrame = now;
  }
  const double t = std::chrono::duration<double>(now - mStart).count();
  double dt = std::chrono::duration<double>(now - mLastFrame).count();
  mLastFrame = now;
  dt = std::min(dt, 0.1);

  GLint prevProgram = 0;
  glGetIntegerv(GL_CURRENT_PROGRAM, &prevProgram);
  const GLboolean prevBlend = glIsEnabled(GL_BLEND);
  const GLboolean prevDepthTest = glIsEnabled(GL_DEPTH_TEST);

  glDisable(GL_DEPTH_TEST);
  glEnable(GL_BLEND);

  if (mState.skyEnabled.load()) drawSky(vpW, vpH, t);
  if (mState.starEnabled.load()) drawStars(vpW, vpH, t, dt);

  glUseProgram(static_cast<GLuint>(prevProgram));
  if (!prevBlend) glDisable(GL_BLEND);
  if (prevDepthTest) glEnable(GL_DEPTH_TEST);
}

}  // namespace sky
