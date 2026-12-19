#pragma once

// GL/EGL-free header: EGLDisplay/EGLSurface/EGLBoolean are plain void*/void*/unsigned int in the
// real Khronos headers, so the hook signature below is ABI-identical without including them here.

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <random>
#include <vector>

namespace sky {

// Lock-free snapshot of ModConfig, written by SkyMod::onConfigChanged (menu thread),
// read every frame by Renderer::onFrame (render thread).
struct RenderState {
  std::atomic<bool> enabled{true};
  std::atomic<bool> skyEnabled{true};
  std::atomic<int> skyMode{0};
  std::atomic<std::uint32_t> skyColor1{0x0e5c4fffu};
  std::atomic<std::uint32_t> skyColor2{0xbdf5ddffu};
  // Fraction of screen height, from top/bottom, where the overlay fades to 0 alpha so it
  // doesn't paint over the HUD icon row (top) or hotbar (bottom). See Detail.md.
  std::atomic<float> uiSafeTop{0.12f};
  std::atomic<float> uiSafeBottom{0.35f};
  // Experimental: also depth-test the overlay quad (GL_GEQUAL vs far=1.0) so it skips any
  // pixel something already wrote depth into. Unverified on device - see Detail.md.
  std::atomic<bool> depthAwareSky{false};
  std::atomic<bool> starEnabled{false};
  std::atomic<std::uint32_t> starColor1{0xfbbf24ffu};
  std::atomic<std::uint32_t> starColor2{0x67e8f9ffu};
  std::atomic<float> starSize{1.0f};
  std::atomic<int> starTrailLength{8};
  std::atomic<float> starSpeed{1.0f};
};

class Renderer {
public:
  // Finds and hooks eglSwapBuffers (libEGL.so). Safe to call once; returns false (and logs)
  // if the symbol can't be found or the hook install fails - the mod just never draws.
  bool install();

  RenderState &state() { return mState; }

  // Invoked from the eglSwapBuffers detour, on the render thread, right before the real
  // swap is called. Never throws; any failure just skips drawing for that frame.
  void onFrame(void *display, void *surface);

private:
  struct Vertex {
    float x, y;
    float r, g, b, a;
  };

  struct Star {
    float x = 0, y = 0, vx = 0, vy = 0;
    double retargetAt = 0;
    std::vector<std::array<float, 2>> trail;
  };

  bool ensureGLObjects();
  unsigned compileProgram(const char *vsSrc, const char *fsSrc);
  void drawSky(int vpW, int vpH, double t);
  void drawStars(int vpW, int vpH, double now, double dt);
  void respawnStar(Star &s, std::mt19937 &rng);

  RenderState mState;
  bool mGLReady = false;
  unsigned mSkyProgram = 0, mSkyVBO = 0;
  int mSkyAPos = -1, mSkyUColor1 = -1, mSkyUColor2 = -1, mSkyUTime = -1, mSkyUMode = -1;
  int mSkyUSafeTop = -1, mSkyUSafeBottom = -1;
  unsigned mDotProgram = 0, mDotVBO = 0;
  int mDotAPos = -1, mDotAColor = -1;
  std::vector<Vertex> mDotVerts;

  std::vector<Star> mStars;
  std::mt19937 mRng{12345u};
  std::chrono::steady_clock::time_point mStart{};
  std::chrono::steady_clock::time_point mLastFrame{};
  bool mHookTried = false, mHooked = false;
  void *mOrigSwap = nullptr;
};

}  // namespace sky
