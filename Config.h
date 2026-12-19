#pragma once

// Keep this header free of Android headers: Config.cpp is compiled a second time on the
// build machine (config_generator.cpp) to generate config.json and config.schema.json.

#include <string>
#include <string_view>

#include <pl/Config.hpp>

namespace sky {

struct ModConfig {
  int version = 1;
  bool enabled = true;
  int skyMode = 0;                       // 0..10, see Schema description
  std::string skyColor1 = "#0e5c4fff";   // main color, #RRGGBBAA
  std::string skyColor2 = "#bdf5ddff";   // fade color, #RRGGBBAA
  float uiSafeTop = 0.12f;                // 0.0..0.3, screen fraction excluded from top
  float uiSafeBottom = 0.35f;             // 0.0..0.6, screen fraction excluded from bottom
  bool depthAwareSky = false;             // experimental, see Detail.md
  bool starEnabled = false;
  std::string starColor1 = "#fbbf24ff";  // star core color
  std::string starColor2 = "#67e8f9ff";  // star trail color
  float starSize = 1.0f;                 // 0.3..3.0
  int starTrailLength = 8;                // 2..30 trail points
  float starSpeed = 1.0f;                 // 0.1..5.0
};

nlohmann::json makeDefaultConfigJson();
nlohmann::json makeConfigSchemaJson();

}  // namespace sky

template <> struct pl::config::Schema<sky::ModConfig> {
  static constexpr std::string_view title = "Look at the Sky Config";
  static constexpr std::string_view description = {};

  static constexpr FieldSchema field(std::string_view name) {
    if (name == "version") return {.readOnly = true};
    if (name == "enabled") return {.title = "Enabled"};
    if (name == "skyMode")
      return {.title = "Sky mode",
              .description = "0 Crystal Web, 1 Liquid Marble, 2 Storm Fracture, 3 Ember Nebula, "
                              "4 Aurora Veil, 5 Dusk Horizon, 6 Void Abyss, 7 Blood Moon, "
                              "8 Solar Flare, 9 Prism Shard, 10 Hex Barrier.",
              .minimum = 0, .maximum = 10};
    if (name == "skyColor1") return {.title = "Sky color 1 (main)"};
    if (name == "skyColor2") return {.title = "Sky color 2 (fade)"};
    if (name == "uiSafeTop")
      return {.title = "UI safe zone (top)",
              .description = "Fraction of screen height, from the top, the overlay avoids - raise if it "
                              "still paints over your top HUD bar/icons.",
              .minimum = 0.0, .maximum = 0.3};
    if (name == "uiSafeBottom")
      return {.title = "UI safe zone (bottom)",
              .description = "Fraction of screen height, from the bottom, the overlay avoids (hotbar area).",
              .minimum = 0.0, .maximum = 0.6};
    if (name == "depthAwareSky")
      return {.title = "Depth-aware sky (experimental)",
              .description = "Also skip pixels something else already drew depth into. Unverified - "
                              "turn off if the sky disappears entirely."};
    if (name == "starEnabled") return {.title = "Floating stars"};
    if (name == "starColor1") return {.title = "Star color 1 (core)"};
    if (name == "starColor2") return {.title = "Star color 2 (trail)"};
    if (name == "starSize") return {.title = "Star size", .minimum = 0.3, .maximum = 3.0};
    if (name == "starTrailLength") return {.title = "Star trail length", .minimum = 2, .maximum = 30};
    if (name == "starSpeed") return {.title = "Star speed", .minimum = 0.1, .maximum = 5.0};
    return {};
  }
};
