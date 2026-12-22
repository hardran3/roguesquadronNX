// SD card paths of the Switch port. The root keeps the NRO, the ROM, mods/, saves/ and mod_config/;
// settings live in config/ and logs in logs/. The first start moves old root files into these folders.
#pragma once

namespace rs64::switchpaths {
inline constexpr const char* kRoot = "sdmc:/switch/rs64recomp";
inline constexpr const char* kConfigDir = "sdmc:/switch/rs64recomp/config";
inline constexpr const char* kLogsDir = "sdmc:/switch/rs64recomp/logs";
inline constexpr const char* kVideoConfig = "sdmc:/switch/rs64recomp/config/roguesq_video.json";
inline constexpr const char* kEnvFile = "sdmc:/switch/rs64recomp/config/roguesq_env.txt";
inline constexpr const char* kNxOptions = "sdmc:/switch/rs64recomp/config/nx_options.txt";
inline constexpr const char* kCheatsDir = "sdmc:/switch/rs64recomp/config";
inline constexpr const char* kStateFile = "sdmc:/switch/rs64recomp/config/switch_state.json";
inline constexpr const char* kModsJson = "sdmc:/switch/rs64recomp/config/mods.json";
inline constexpr const char* kInputConfig = "sdmc:/switch/rs64recomp/config/roguesq_input.json";
}
