// Switch settings startup:
// - HUD Placement defaults to FULL (1) until roguesq_video.json gives another value.
// - The first run of this build clears the old display values written by earlier Switch test builds,
//   so the new defaults (16:9, 720p, HUD FULL) take effect once. A marker keeps later player changes.

#include <cstdio>
#include <fstream>
#include <string>

#include "json/json.hpp"
#include "util/settings_file.h"
#include "video/video_config.h"

namespace {
constexpr const char* kConfigPath = "sdmc:/switch/rs64recomp/roguesq_video.json";
constexpr const char* kMarkerPath = "sdmc:/switch/rs64recomp/switch_settings_v1.txt";
}

extern "C" void rs64_switch_prepare_settings(void) {
    rs64::video::set_hud_placement(1.0f);

    {
        std::ifstream marker(kMarkerPath, std::ios::binary);
        if (marker.is_open()) return;
    }

    bool done = true;
    bool have_text = false;
    std::string text;

    {
        std::ifstream in(kConfigPath, std::ios::binary);

        if (in.is_open()) {
            nlohmann::json j;

            if (rs64::settings::parse_file(in, kConfigPath, j) && j.is_object()) {
                for (const char* key : { "widescreen", "resolutionScale", "hudPlacement" }) j.erase(key);

                // Remove raw display overrides too, in case a copied config carries them.
                if (j.contains("advanced") && j["advanced"].is_object()) {
                    for (const char* key : { "aspectRatio", "resolution", "resolutionMultiplier" }) j["advanced"].erase(key);
                }

                text = j.dump(2) + "\n";
                have_text = true;
            }
            // A bad file is left for the renderer: it keeps the file as .bad and writes new defaults.
        }
    }

    // Close the input before replacing the file: Horizon refuses to replace an open file.
    if (have_text) {
        done = rs64::settings::write_file(kConfigPath, text, false);

        if (done) {
            fprintf(stderr, "[Switch] cleared old display values from roguesq_video.json\n");
        } else {
            fprintf(stderr, "[Switch] cannot update roguesq_video.json for the new display defaults\n");
        }
    }

    if (done && !rs64::settings::write_file(kMarkerPath, "1\n", false)) {
        fprintf(stderr, "[Switch] cannot write %s\n", kMarkerPath);
    }
}
