#pragma once

#include <chrono>
#include <string>

#include <pl/Config.hpp>
#include <pl/Mod.hpp>

#include "Config.h"
#include "Renderer.h"

namespace sky {

class SkyMod {
public:
  static SkyMod &instance();
  SkyMod();

  [[nodiscard]] ll::mod::NativeMod &getSelf() const { return mSelf; }
  bool load();
  bool enable();
  bool disable();
  bool unload();

  void log(const std::string &line);
  void onConfigChanged(const std::string &key, const std::string &value);

private:
  void applyConfig();
  void markDirty();

  ll::mod::NativeMod &mSelf;
  pl::config::ConfigFile<ModConfig> mCfgFile{ModConfig{}, {}, {}};
  Renderer mRenderer;
  std::chrono::steady_clock::time_point mLastSave{};
  bool mDirty = false;
};

}  // namespace sky
