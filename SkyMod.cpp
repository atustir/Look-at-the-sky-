#include "SkyMod.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>

#include <pl/ModMenu.hpp>
#include <pl/ModMenuConfig.hpp>

namespace sky {
namespace {

constexpr const char *kModuleId = "look_at_the_sky.main";

constexpr std::array<const char *, 11> kSkyModeNames = {
    "Crystal Web",  "Liquid Marble", "Storm Fracture", "Ember Nebula", "Aurora Veil", "Dusk Horizon",
    "Void Abyss",   "Blood Moon",    "Solar Flare",    "Prism Shard",  "Hex Barrier"};

template <class T>
std::string asText(const T &v) {
  if constexpr (std::is_convertible_v<const T &, std::string_view>) return std::string(std::string_view(v));
  else return std::to_string(v);
}
bool asBool(const std::string &v) { return v == "true" || v == "1" || v == "True" || v == "on"; }

bool isValidHexColor(const std::string &s) {
  const std::string body = (!s.empty() && s[0] == '#') ? s.substr(1) : s;
  if (body.size() != 6 && body.size() != 8) return false;
  for (char c : body)
    if (!std::isxdigit(static_cast<unsigned char>(c))) return false;
  return true;
}

std::uint32_t parseHexColor(const std::string &in, std::uint32_t fallback) {
  std::string body = (!in.empty() && in[0] == '#') ? in.substr(1) : in;
  if (body.size() != 6 && body.size() != 8) return fallback;
  for (char c : body)
    if (!std::isxdigit(static_cast<unsigned char>(c))) return fallback;
  if (body.size() == 6) body += "ff";
  try {
    return static_cast<std::uint32_t>(std::stoul(body, nullptr, 16));
  } catch (...) {
    return fallback;
  }
}

std::string buildSchemaJson() {
  using namespace pl::modmenu;
  ConfigSchemaBuilder b;
  b.category("sky", "Sky").category("star", "Floating star").defaultCategory("sky");

  {
    ConfigNodeV2 n;
    n.id = "skyMode";
    n.key = "skyMode";
    n.category = "sky";
    n.title = "Sky mode";
    n.description = "Pick one of the 11 looks.";
    n.type = ConfigControlTypeV2::Choice;
    n.choiceStyle = ConfigChoiceStyleV2::Dropdown;
    n.defaultValue = "0";
    for (int i = 0; i < static_cast<int>(kSkyModeNames.size()); ++i) {
      ConfigOptionV2 opt;
      opt.value = std::to_string(i);
      opt.label = kSkyModeNames[static_cast<std::size_t>(i)];
      n.options.push_back(std::move(opt));
    }
    b.node(std::move(n));
  }
  {
    ConfigNodeV2 n;
    n.id = "skyColor1";
    n.key = "skyColor1";
    n.category = "sky";
    n.title = "Sky color 1 (main)";
    n.type = ConfigControlTypeV2::Color;
    n.defaultValue = "#0e5c4fff";
    b.node(std::move(n));
  }
  {
    ConfigNodeV2 n;
    n.id = "skyColor2";
    n.key = "skyColor2";
    n.category = "sky";
    n.title = "Sky color 2 (fade)";
    n.type = ConfigControlTypeV2::Color;
    n.defaultValue = "#bdf5ddff";
    b.node(std::move(n));
  }
  {
    ConfigNodeV2 n;
    n.id = "uiSafeTop";
    n.key = "uiSafeTop";
    n.category = "sky";
    n.title = "UI safe zone (top)";
    n.description = "Raise if the sky still paints over your top HUD bar/icons.";
    n.type = ConfigControlTypeV2::SliderFloat;
    n.defaultValue = "0.12";
    n.minValue = "0.0";
    n.maxValue = "0.3";
    n.step = "0.01";
    b.node(std::move(n));
  }
  {
    ConfigNodeV2 n;
    n.id = "uiSafeBottom";
    n.key = "uiSafeBottom";
    n.category = "sky";
    n.title = "UI safe zone (bottom)";
    n.description = "Protects the hotbar area.";
    n.type = ConfigControlTypeV2::SliderFloat;
    n.defaultValue = "0.35";
    n.minValue = "0.0";
    n.maxValue = "0.6";
    n.step = "0.01";
    b.node(std::move(n));
  }
  {
    ConfigNodeV2 n;
    n.id = "depthAwareSky";
    n.key = "depthAwareSky";
    n.category = "sky";
    n.title = "Depth-aware sky (experimental)";
    n.description = "Unverified - turn off if the sky disappears entirely.";
    n.type = ConfigControlTypeV2::Toggle;
    n.defaultValue = "false";
    b.node(std::move(n));
  }
  {
    ConfigNodeV2 n;
    n.id = "starEnabled";
    n.key = "starEnabled";
    n.category = "star";
    n.title = "Floating stars";
    n.type = ConfigControlTypeV2::Toggle;
    n.defaultValue = "false";
    b.node(std::move(n));
  }
  {
    ConfigNodeV2 n;
    n.id = "starColor1";
    n.key = "starColor1";
    n.category = "star";
    n.title = "Star color 1 (core)";
    n.type = ConfigControlTypeV2::Color;
    n.defaultValue = "#fbbf24ff";
    b.node(std::move(n));
  }
  {
    ConfigNodeV2 n;
    n.id = "starColor2";
    n.key = "starColor2";
    n.category = "star";
    n.title = "Star color 2 (trail)";
    n.type = ConfigControlTypeV2::Color;
    n.defaultValue = "#67e8f9ff";
    b.node(std::move(n));
  }
  {
    ConfigNodeV2 n;
    n.id = "starSize";
    n.key = "starSize";
    n.category = "star";
    n.title = "Star size";
    n.type = ConfigControlTypeV2::SliderFloat;
    n.defaultValue = "1.0";
    n.minValue = "0.3";
    n.maxValue = "3.0";
    n.step = "0.1";
    b.node(std::move(n));
  }
  {
    ConfigNodeV2 n;
    n.id = "starTrailLength";
    n.key = "starTrailLength";
    n.category = "star";
    n.title = "Star trail length";
    n.type = ConfigControlTypeV2::SliderInt;
    n.defaultValue = "8";
    n.minValue = "2";
    n.maxValue = "30";
    n.step = "1";
    b.node(std::move(n));
  }
  {
    ConfigNodeV2 n;
    n.id = "starSpeed";
    n.key = "starSpeed";
    n.category = "star";
    n.title = "Star speed";
    n.type = ConfigControlTypeV2::SliderFloat;
    n.defaultValue = "1.0";
    n.minValue = "0.1";
    n.maxValue = "5.0";
    n.step = "0.1";
    b.node(std::move(n));
  }
  return b.toJson();
}

}  // namespace

SkyMod &SkyMod::instance() {
  static SkyMod inst;
  return inst;
}

SkyMod::SkyMod() : mSelf(*ll::mod::NativeMod::current()) {}

void SkyMod::log(const std::string &raw) {
  getSelf().getLogger().info("{}", raw);
}

void SkyMod::applyConfig() {
  const auto &c = mCfgFile.value();
  auto &st = mRenderer.state();
  st.enabled = c.enabled;
  st.skyEnabled = true;
  st.skyMode = std::clamp(c.skyMode, 0, 10);
  st.skyColor1 = parseHexColor(c.skyColor1, 0x0e5c4fffu);
  st.skyColor2 = parseHexColor(c.skyColor2, 0xbdf5ddffu);
  st.uiSafeTop = std::clamp(c.uiSafeTop, 0.0f, 0.3f);
  st.uiSafeBottom = std::clamp(c.uiSafeBottom, 0.0f, 0.6f);
  st.depthAwareSky = c.depthAwareSky;
  st.starEnabled = c.starEnabled;
  st.starColor1 = parseHexColor(c.starColor1, 0xfbbf24ffu);
  st.starColor2 = parseHexColor(c.starColor2, 0x67e8f9ffu);
  st.starSize = std::clamp(c.starSize, 0.3f, 3.0f);
  st.starTrailLength = std::clamp(c.starTrailLength, 2, 30);
  st.starSpeed = std::clamp(c.starSpeed, 0.1f, 5.0f);
}

void SkyMod::markDirty() {
  const auto now = std::chrono::steady_clock::now();
  if (now - mLastSave > std::chrono::milliseconds(800)) {
    mCfgFile.save();
    mLastSave = now;
    mDirty = false;
  } else {
    mDirty = true;
  }
}

void SkyMod::onConfigChanged(const std::string &key, const std::string &v) {
  auto &c = mCfgFile.value();
  try {
    if (key == "skyMode") {
      c.skyMode = std::clamp(std::stoi(v), 0, 10);
    } else if (key == "skyColor1") {
      if (isValidHexColor(v)) c.skyColor1 = v;
    } else if (key == "skyColor2") {
      if (isValidHexColor(v)) c.skyColor2 = v;
    } else if (key == "uiSafeTop") {
      c.uiSafeTop = std::clamp(std::stof(v), 0.0f, 0.3f);
    } else if (key == "uiSafeBottom") {
      c.uiSafeBottom = std::clamp(std::stof(v), 0.0f, 0.6f);
    } else if (key == "depthAwareSky") {
      c.depthAwareSky = asBool(v);
    } else if (key == "starEnabled") {
      c.starEnabled = asBool(v);
    } else if (key == "starColor1") {
      if (isValidHexColor(v)) c.starColor1 = v;
    } else if (key == "starColor2") {
      if (isValidHexColor(v)) c.starColor2 = v;
    } else if (key == "starSize") {
      c.starSize = std::clamp(std::stof(v), 0.3f, 3.0f);
    } else if (key == "starTrailLength") {
      c.starTrailLength = std::clamp(std::stoi(v), 2, 30);
    } else if (key == "starSpeed") {
      c.starSpeed = std::clamp(std::stof(v), 0.1f, 5.0f);
    } else {
      return;
    }
  } catch (...) {
    return;
  }
  applyConfig();
  markDirty();
}

bool SkyMod::load() {
  auto &self = getSelf();
  std::error_code ec;
  std::filesystem::create_directories(self.getConfigDir(), ec);
  const auto path = self.getConfigDir() / "config.json";
  mCfgFile = pl::config::ConfigFile<ModConfig>(ModConfig{}, path, path.parent_path() / "config.schema.json");
  if (!mCfgFile.load()) self.getLogger().warn("Could not read or write config.json - using defaults.");
  applyConfig();

  if (!mRenderer.install()) {
    log("eglSwapBuffers hook not installed - sky/star overlay will not draw. See Detail.md.");
  } else {
    log("eglSwapBuffers hooked - overlay renderer ready.");
  }
  return true;
}

bool SkyMod::enable() {
  const auto &c = mCfgFile.value();
  const bool ok = pl::modmenu::ModuleBuilder(kModuleId, "Look at the Sky")
                      .modId(getSelf().getId())
                      .description("self explanatory")
                      .defaultEnabled(c.enabled)
                      .onToggle([](std::string_view, bool enabled) {
                        auto &m = SkyMod::instance();
                        m.mCfgFile.value().enabled = enabled;
                        m.applyConfig();
                        m.markDirty();
                      })
                      .onConfigChanged([](auto &&, auto &&key, auto &&value) {
                        SkyMod::instance().onConfigChanged(asText(key), asText(value));
                      })
                      .registerModule();
  if (ok) pl::modmenu::setConfigSchemaJson(kModuleId, buildSchemaJson());
  pl::modmenu::setModuleEnabled(kModuleId, c.enabled);
  log(std::string("registerModule returned ") + (ok ? "true" : "false"));
  return ok;
}

bool SkyMod::disable() {
  pl::modmenu::clearConfigSchema(kModuleId);
  pl::modmenu::unregisterModule(kModuleId);
  mCfgFile.save();
  return true;
}

bool SkyMod::unload() { return true; }

}  // namespace sky
