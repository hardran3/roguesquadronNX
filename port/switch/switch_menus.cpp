// Built-in menu definitions for the Switch build: DISPLAY SETTINGS, EXTRA and FLIGHT SETTINGS
// under GAME SETTINGS (front end and pause menu). No mods are needed for these pages.

extern "C" const char* rs64_switch_menu_json(void) {
    return R"SWITCH_MENU({
  "hide": {
    "game_settings": ["auto_roll", "auto_level", "free_camera", "crosshairs", "restore_defaults"],
    "pause_game_settings": ["auto_roll", "auto_level", "free_camera", "crosshairs"]
  },
  "buttons": [
    { "id": "flt_open", "menu": "game_settings", "type": "submenu", "page": "flight", "index": 0,
      "label": { "en": "FLIGHT SETTINGS", "de": "FLUG-EINSTELLUNGEN", "fr": "REGLAGES VOL" },
      "title": { "en": "FLIGHT SETTINGS", "de": "FLUG-EINSTELLUNGEN", "fr": "REGLAGES VOL" } },
    { "id": "ds_open", "menu": "game_settings", "type": "submenu", "page": "display", "replace": "high_resolution",
      "label": { "en": "DISPLAY SETTINGS", "de": "ANZEIGE", "fr": "AFFICHAGE" },
      "title": { "en": "DISPLAY SETTINGS", "de": "ANZEIGE", "fr": "AFFICHAGE" } },
    { "id": "extra_open", "menu": "game_settings", "type": "submenu", "page": "extra", "after": "high_resolution",
      "label": { "en": "EXTRA", "de": "EXTRAS", "fr": "EXTRAS" },
      "title": { "en": "EXTRA", "de": "EXTRAS", "fr": "EXTRAS" } },

    { "id": "flt_pause_open", "menu": "pause_game_settings", "type": "submenu", "page": "flight", "index": 0,
      "label": { "en": "FLIGHT SETTINGS", "de": "FLUG-EINSTELLUNGEN", "fr": "REGLAGES VOL" } },
    { "id": "ds_pause_open", "menu": "pause_game_settings", "type": "submenu", "page": "display",
      "label": { "en": "DISPLAY SETTINGS", "de": "ANZEIGE", "fr": "AFFICHAGE" } },
    { "id": "extra_pause_open", "menu": "pause_game_settings", "type": "submenu", "page": "extra", "before": "back",
      "label": { "en": "EXTRA", "de": "EXTRAS", "fr": "EXTRAS" } },

    { "id": "ds_resolution", "menu": "display", "type": "cycle", "cycle": "switch_resolution",
      "label": { "en": "RESOLUTION", "de": "AUFLÖSUNG", "fr": "RESOLUTION" } },
    { "id": "ds_widescreen", "menu": "display", "type": "toggle", "toggle": "widescreen",
      "label_on":  { "en": "WIDESCREEN: ON",  "de": "BREITBILD: AN",  "fr": "ECRAN LARGE: OUI" },
      "label_off": { "en": "WIDESCREEN: OFF", "de": "BREITBILD: AUS", "fr": "ECRAN LARGE: NON" } },
    { "id": "ds_hud_placement", "menu": "display", "type": "cycle", "cycle": "hud_placement", "requires": "widescreen",
      "label": { "en": "HUD TO EDGES", "de": "HUD AN DEN RAND", "fr": "HUD AUX BORDS" },
      "labels": [ { "en": "OFF", "de": "AUS", "fr": "NON" }, {}, {}, {},
                  { "en": "FULL", "de": "GANZ", "fr": "TOTAL" } ],
      "label_other": { "en": "CUSTOM", "de": "EIGENE", "fr": "PERSO" } },
    { "id": "ds_frame_limit", "menu": "display", "type": "cycle", "cycle": "frame_limit",
      "label": { "en": "FRAME LIMIT", "de": "BILDRATE", "fr": "LIMITE D IMAGES" },
      "labels": [ { "en": "30 FPS", "de": "30 FPS", "fr": "30 FPS" },
                  { "en": "60 FPS", "de": "60 FPS", "fr": "60 FPS" } ],
      "label_other": { "en": "60 FPS", "de": "60 FPS", "fr": "60 FPS" } },

    { "id": "skip_intro", "menu": "extra", "type": "toggle", "toggle": "skip_intro",
      "label_on":  { "en": "SKIP INTRO: ON",  "de": "INTRO ÜBERSPRINGEN: AN",  "fr": "PASSER INTRO: OUI" },
      "label_off": { "en": "SKIP INTRO: OFF", "de": "INTRO ÜBERSPRINGEN: AUS", "fr": "PASSER INTRO: NON" } },
    { "id": "skip_any_cutscene", "menu": "extra", "type": "toggle", "toggle": "skip_any_cutscene",
      "label_on":  { "en": "SKIP ANY CUTSCENE: ON",  "de": "ALLE SZENEN ÜBERSPRINGEN: AN",  "fr": "PASSER SCENES: OUI" },
      "label_off": { "en": "SKIP ANY CUTSCENE: OFF", "de": "ALLE SZENEN ÜBERSPRINGEN: AUS", "fr": "PASSER SCENES: NON" } },

    { "id": "flt_auto_roll", "menu": "flight", "type": "toggle", "toggle": "auto_roll",
      "label_on": { "en": "AUTO ROLL: ON", "de": "AUTO ROLLEN: AN", "fr": "PILOTE AUTO: OUI" },
      "label_off": { "en": "AUTO ROLL: OFF", "de": "AUTO ROLLEN: AUS", "fr": "PILOTE AUTO: NON" } },
    { "id": "flt_auto_bank", "menu": "flight", "type": "toggle", "toggle": "auto_bank",
      "label_on": { "en": "AUTO BANK: ON", "de": "AUTO NEIGEN: AN", "fr": "INCLINAISON AUTO: OUI" },
      "label_off": { "en": "AUTO BANK: OFF", "de": "AUTO NEIGEN: AUS", "fr": "INCLINAISON AUTO: NON" } },
    { "id": "flt_auto_level", "menu": "flight", "type": "toggle", "toggle": "auto_level",
      "label_on": { "en": "AUTO LEVEL: ON", "de": "AUTO LEVEL: AN", "fr": "NIVEAU AUTO: OUI" },
      "label_off": { "en": "AUTO LEVEL: OFF", "de": "AUTO LEVEL: AUS", "fr": "NIVEAU AUTO: NON" } },
    { "id": "flt_free_camera", "menu": "flight", "type": "toggle", "toggle": "free_camera",
      "label_on": { "en": "FREE CAMERA: ON", "de": "FREIE KAMERA: AN", "fr": "CAMERA LIBRE: OUI" },
      "label_off": { "en": "FREE CAMERA: OFF", "de": "FREIE KAMERA: AUS", "fr": "CAMERA LIBRE: NON" } },
    { "id": "flt_start_view", "menu": "flight", "type": "cycle", "cycle": "start_view",
      "label": { "en": "STARTING VIEW", "de": "STARTANSICHT", "fr": "VUE DE DEPART" },
      "labels": [ { "en": "STANDARD", "de": "STANDARD", "fr": "STANDARD" }, { "en": "COCKPIT", "de": "COCKPIT", "fr": "COCKPIT" },
                  { "en": "CLOSE", "de": "NAH", "fr": "PROCHE" }, { "en": "FAR", "de": "FERN", "fr": "LOINTAINE" },
                  { "en": "FARTHEST", "de": "SEHR FERN", "fr": "TRES LOINTAINE" } ] },
    { "id": "flt_crosshairs", "menu": "flight", "type": "toggle", "toggle": "crosshairs",
      "label_on": { "en": "CROSSHAIRS: ON", "de": "FADENKREUZ: AN", "fr": "MIRE: OUI" },
      "label_off": { "en": "CROSSHAIRS: OFF", "de": "FADENKREUZ: AUS", "fr": "MIRE: NON" } },
    { "id": "flt_reset", "menu": "flight", "type": "action", "action": "reset_flight", "gap_after": 24,
      "label": { "en": "RESET TO DEFAULTS", "de": "STANDARDWERTE", "fr": "PAR DEFAUT" } }
  ]
})SWITCH_MENU";
}

// Applied after the built-in pages and every enabled mod's menu file: keeps the Switch rows on the shared
// DISPLAY SETTINGS/EXTRA pages and removes rows that do nothing on Switch (ray tracing, HDR, renderer
// backend, frame interpolation, target fps, VR, desktop save log, duplicate starting view rows).
extern "C" const char* rs64_switch_override_json(void) {
    return R"SWITCH_OVERRIDE({
  "remove": [
    "ds_fullscreen",
    "ds_rt_open", "rt_lights", "rt_shadows", "rt_soft_shadows", "rt_fog_shafts", "rt_ao", "rt_gi", "rt_reflections",
    "ds_hdr_open", "hdr_output", "hdr_white_auto", "hdr_paper_white", "hdr_boost",
    "ds_restart_note", "ds_graphics_api", "ds_frame_interpolation", "ds_target_fps", "ds_vr_mode",
    "save_log", "start_view", "start_view_pause",
    "ctl_mouse_sensitivity", "ctl_mouse_smoothing", "ctl_trigger_resistance"
  ],
  "buttons": [
    { "id": "ds_resolution", "menu": "display", "type": "cycle", "cycle": "switch_resolution",
      "label": { "en": "RESOLUTION", "de": "AUFLÖSUNG", "fr": "RESOLUTION" } },
    { "id": "ds_hud_placement", "menu": "display", "type": "cycle", "cycle": "hud_placement", "requires": "widescreen",
      "label": { "en": "HUD TO EDGES", "de": "HUD AN DEN RAND", "fr": "HUD AUX BORDS" },
      "labels": [ { "en": "OFF", "de": "AUS", "fr": "NON" }, {}, {}, {},
                  { "en": "FULL", "de": "GANZ", "fr": "TOTAL" } ],
      "label_other": { "en": "CUSTOM", "de": "EIGENE", "fr": "PERSO" } }
  ]
})SWITCH_OVERRIDE";
}
