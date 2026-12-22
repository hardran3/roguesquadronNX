// Switch settings startup:
// - HUD Placement defaults to FULL (1) until config/roguesq_video.json gives another value.
// - State v1: the first run cleared old display values written by earlier Switch test builds,
//   so the new defaults (16:9 and HUD FULL) took effect once. Later player changes stay.
// - State v2: the first run sets terrain detail to its Switch default 1, because old configs
//   saved 4 from other platforms. Later menu changes and ROGUESQ_F5_STATIC_TERRAIN_SUB stay.
// The state lives in config/switch_state.json; the old marker files switch_settings_v1.txt and
// switch_settings_v2.txt are migrated once and removed.

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

#include "json/json.hpp"
#include "switch_paths.h"
#include "util/settings_file.h"
#include "video/video_config.h"

namespace {
constexpr const char* kConfigPath = rs64::switchpaths::kVideoConfig;
constexpr const char* kStatePath = rs64::switchpaths::kStateFile;
constexpr const char* kOldMarkerV1Path = "sdmc:/switch/rs64recomp/switch_settings_v1.txt";
constexpr const char* kOldMarkerV2Path = "sdmc:/switch/rs64recomp/switch_settings_v2.txt";

struct SwitchState {
    bool display_defaults_v1 = false;
    bool terrain_default_v2 = false;
};

bool marker_exists(const char* path) {
    std::ifstream marker(path, std::ios::binary);
    return marker.is_open();
}

bool load_state(SwitchState& state) {
    std::ifstream in(kStatePath, std::ios::binary);
    if (!in.is_open()) {
        return false;
    }
    nlohmann::json j;
    if (!rs64::settings::parse_file(in, kStatePath, j) || !j.is_object()) {
        return false;
    }
    state.display_defaults_v1 = j.value("display_defaults_v1", false);
    state.terrain_default_v2 = j.value("terrain_default_v2", false);
    return true;
}

bool write_state(const SwitchState& state) {
    nlohmann::json j = {
        { "version", 2 },
        { "display_defaults_v1", state.display_defaults_v1 },
        { "terrain_default_v2", state.terrain_default_v2 },
    };
    if (!rs64::settings::write_file(kStatePath, j.dump(2) + "\n", false)) {
        fprintf(stderr, "[Switch] cannot write %s\n", kStatePath);
        return false;
    }
    return true;
}

// Rewrites the config once with edit(). A bad file is left for the renderer: it keeps .bad and writes new defaults.
template <class F>
bool edit_config(F&& edit, const char* done, const char* fail) {
    bool ok = true;
    bool have_text = false;
    std::string text;

    {
        std::ifstream in(kConfigPath, std::ios::binary);
        if (in.is_open()) {
            nlohmann::json j;
            if (rs64::settings::parse_file(in, kConfigPath, j) && j.is_object()) {
                edit(j);
                text = j.dump(2) + "\n";
                have_text = true;
            }
        }
    }

    // Close the input before replacing the file: Horizon refuses to replace an open file.
    if (have_text) {
        ok = rs64::settings::write_file(kConfigPath, text, false);
        if (ok) {
            fprintf(stderr, "[Switch] %s\n", done);
        } else {
            fprintf(stderr, "[Switch] cannot update roguesq_video.json: %s\n", fail);
        }
    }
    return ok;
}
}

extern "C" void rs64_switch_prepare_settings(void) {
    rs64::video::set_hud_placement(1.0f);

    std::error_code ec;
    std::filesystem::create_directories(rs64::switchpaths::kConfigDir, ec);

    SwitchState state;
    const bool have_state = load_state(state);
    const bool old_v1 = marker_exists(kOldMarkerV1Path);
    const bool old_v2 = marker_exists(kOldMarkerV2Path);
    if (old_v1) state.display_defaults_v1 = true;
    if (old_v2) state.terrain_default_v2 = true;
    bool changed = !have_state || old_v1 || old_v2;

    if (!state.display_defaults_v1) {
        const bool done = edit_config([](nlohmann::json& j) {
            for (const char* key : { "widescreen", "resolutionScale", "hudPlacement" }) j.erase(key);

            // Remove raw display overrides too, in case a copied config carries them.
            if (j.contains("advanced") && j["advanced"].is_object()) {
                for (const char* key : { "aspectRatio", "resolution", "resolutionMultiplier" }) j["advanced"].erase(key);
            }
        }, "cleared old display values from roguesq_video.json", "clearing old display values failed");
        if (done) {
            state.display_defaults_v1 = true;
            changed = true;
        }
    }

    if (!state.terrain_default_v2) {
        // Switch default is 1 (one quad per height sample); old configs carry the old default 4.
        const bool done = edit_config([](nlohmann::json& j) {
            if (j.contains("terrainTessellation")) j["terrainTessellation"] = 1;
        }, "set terrain detail to the Switch default 1 in roguesq_video.json", "setting terrain detail failed");
        if (done) {
            state.terrain_default_v2 = true;
            changed = true;
        }
    }

    if (changed && write_state(state)) {
        std::remove(kOldMarkerV1Path);
        std::remove(kOldMarkerV2Path);
    }
}
