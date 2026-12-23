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
    "ctl_mouse_sensitivity", "ctl_mouse_smoothing", "ctl_trigger_resistance",
    "ds_antialiasing", "ds_draw_distance", "ds_vsync", "ds_triple_buffering", "ds_advanced_open",
    "ds_legacy_terrain", "ds_terrain_tessellation", "ds_cutscene_draw_distance",
    "ds_texture_filter", "ds_upscale_filter", "ds_fsr_sharpness", "ds_mako_sharpness",
    "ds_lsfg_mode", "ds_lsfg_quality", "ds_lsfg_motion_detail"
  ],
  "buttons": [
    { "id": "ds_resolution", "menu": "display", "type": "cycle", "cycle": "switch_resolution",
      "label": { "en": "RESOLUTION", "de": "AUFLÖSUNG", "fr": "RESOLUTION" } },
    { "id": "ds_hud_placement", "menu": "display", "type": "cycle", "cycle": "hud_placement", "requires": "widescreen",
      "label": { "en": "HUD TO EDGES", "de": "HUD AN DEN RAND", "fr": "HUD AUX BORDS" },
      "labels": [ { "en": "OFF", "de": "AUS", "fr": "NON" }, {}, {}, {},
                  { "en": "FULL", "de": "GANZ", "fr": "TOTAL" } ],
      "label_other": { "en": "CUSTOM", "de": "EIGENE", "fr": "PERSO" } },

    { "id": "ds_vsync", "menu": "display", "type": "toggle", "toggle": "vsync", "requires": "mod:display-settings",
      "label_on":  { "en": "V-SYNC: ON",  "de": "V-SYNC: AN",  "fr": "V-SYNC: OUI" },
      "label_off": { "en": "V-SYNC: OFF", "de": "V-SYNC: AUS", "fr": "V-SYNC: NON" } },
    { "id": "ds_triple_buffering", "menu": "display", "type": "toggle", "toggle": "triple_buffering", "requires": "mod:display-settings",
      "label_on":  { "en": "TRIPLE BUFFERING: ON",  "de": "DREIFACHPUFFER: AN",  "fr": "TRIPLE TAMPON: OUI" },
      "label_off": { "en": "TRIPLE BUFFERING: OFF", "de": "DREIFACHPUFFER: AUS", "fr": "TRIPLE TAMPON: NON" } },

    { "id": "ds_world_open", "menu": "display", "type": "submenu", "page": "world", "requires": "mod:display-settings",
      "label": { "en": "WORLD DETAIL", "de": "WELTDETAIL", "fr": "DETAIL DU MONDE" },
      "title": { "en": "WORLD DETAIL", "de": "WELTDETAIL", "fr": "DETAIL DU MONDE" } },
    { "id": "ds_image_open", "menu": "display", "type": "submenu", "page": "image", "requires": "mod:display-settings",
      "label": { "en": "IMAGE QUALITY", "de": "BILDQUALITÄT", "fr": "QUALITE D IMAGE" },
      "title": { "en": "IMAGE QUALITY", "de": "BILDQUALITÄT", "fr": "QUALITE D IMAGE" } },
    { "id": "ds_lsfg_open", "menu": "display", "type": "submenu", "page": "framegen",
      "requires": ["mod:display-settings", "frame_limit_30"],
      "label": { "en": "FRAME GENERATION", "de": "BILDERZEUGUNG", "fr": "GENERATION D IMAGES" },
      "title": { "en": "FRAME GENERATION", "de": "BILDERZEUGUNG", "fr": "GENERATION D IMAGES" } },

    { "id": "ds_draw_distance", "menu": "world", "type": "cycle", "cycle": "draw_distance",
      "label": { "en": "DRAW DISTANCE", "de": "SICHTWEITE", "fr": "DISTANCE DE VUE" } },
    { "id": "ds_cutscene_draw_distance", "menu": "world", "type": "toggle", "toggle": "cutscene_draw_distance",
      "label_on":  { "en": "CUTSCENE DRAW DISTANCE: ON",  "de": "FILM-SICHTWEITE: AN",  "fr": "VUE DES CINEMATIQUES: OUI" },
      "label_off": { "en": "CUTSCENE DRAW DISTANCE: OFF", "de": "FILM-SICHTWEITE: AUS", "fr": "VUE DES CINEMATIQUES: NON" } },
    { "id": "ds_terrain_tessellation", "menu": "world", "type": "cycle", "cycle": "terrain_tessellation", "requires": "!legacy_terrain",
      "label": { "en": "TERRAIN TESSELLATION", "de": "GELAENDE-DETAIL", "fr": "DETAIL DU TERRAIN" },
      "labels": [ { "en": "LOW", "de": "NIEDRIG", "fr": "BAS" }, { "en": "MEDIUM", "de": "MITTEL", "fr": "MOYEN" },
                  { "en": "HIGH", "de": "HOCH", "fr": "HAUT" }, { "en": "ULTRA", "de": "ULTRA", "fr": "ULTRA" } ],
      "label_other": { "en": "CUSTOM", "de": "EIGENE", "fr": "PERSO" } },
    { "id": "ds_legacy_terrain", "menu": "world", "type": "toggle", "toggle": "legacy_terrain",
      "label_on":  { "en": "LEGACY TERRAIN: ON",  "de": "ALTES GELAENDE: AN",  "fr": "ANCIEN TERRAIN: OUI" },
      "label_off": { "en": "LEGACY TERRAIN: OFF", "de": "ALTES GELAENDE: AUS", "fr": "ANCIEN TERRAIN: NON" } },

    { "id": "ds_antialiasing", "menu": "image", "type": "cycle", "cycle": "antialiasing",
      "label": { "en": "ANTI-ALIASING", "de": "KANTENGLÄTTUNG", "fr": "ANTICRENELAGE" },
      "labels": [ { "en": "OFF", "de": "AUS", "fr": "NON" } ],
      "label_other": { "en": "CUSTOM", "de": "EIGENE", "fr": "PERSO" } },
    { "id": "ds_upscale_filter", "menu": "image", "type": "cycle", "cycle": "upscale_filter",
      "label": { "en": "UPSCALE FILTER", "de": "SKALIERUNGSFILTER", "fr": "FILTRE D'AGRANDISSEMENT" },
      "labels": [ { "en": "NEAREST", "de": "NÄCHSTER", "fr": "PLUS PROCHE" },
                  { "en": "LINEAR", "de": "LINEAR", "fr": "LINEAIRE" },
                  { "en": "AA PIXEL", "de": "AA-PIXEL", "fr": "PIXEL AA" },
                  { "en": "FSR FULL", "de": "FSR VOLL", "fr": "FSR COMPLET" },
                  { "en": "FSR LITE", "de": "FSR LEICHT", "fr": "FSR LEGER" },
                  { "en": "MAKO", "de": "MAKO", "fr": "MAKO" } ] },
    { "id": "ds_fsr_sharpness", "menu": "image", "type": "slider", "slider": "fsr_sharpness", "requires": "upscale_fsr_full",
      "label": { "en": "FSR SHARPNESS", "de": "FSR-SCHAERFE", "fr": "NETTETE FSR" },
      "min": 0, "max": 200, "step": 5 },
    { "id": "ds_mako_sharpness", "menu": "image", "type": "slider", "slider": "mako_sharpness", "requires": "upscale_mako",
      "label": { "en": "MAKO SHARPNESS", "de": "MAKO-SCHAERFE", "fr": "NETTETE MAKO" },
      "min": 0, "max": 100, "step": 5 },
    { "id": "ds_texture_filter", "menu": "image", "type": "cycle", "cycle": "texture_filter",
      "label": { "en": "TEXTURE FILTER", "de": "TEXTURFILTER", "fr": "FILTRE DE TEXTURE" },
      "labels": [ { "en": "BILINEAR", "de": "BILINEAR", "fr": "BILINEAIRE" },
                  { "en": "3-POINT", "de": "3-PUNKT", "fr": "3 POINTS" } ] },

    { "id": "ds_lsfg_mode", "menu": "framegen", "type": "cycle", "cycle": "lsfg_mode",
      "label": { "en": "FRAME GENERATION (LSFG)", "de": "BILDERZEUGUNG (LSFG)", "fr": "GENERATION D IMAGES (LSFG)" },
      "labels": [ { "en": "OFF", "de": "AUS", "fr": "NON" },
                  { "en": "30X2", "de": "30X2", "fr": "30X2" } ],
      "label_other": { "en": "OFF", "de": "AUS", "fr": "NON" } },
    { "id": "ds_lsfg_quality", "menu": "framegen", "type": "cycle", "cycle": "lsfg_quality", "requires": "lsfg_on",
      "label": { "en": "LSFG QUALITY", "de": "LSFG-QUALITAET", "fr": "QUALITE LSFG" },
      "labels": [ { "en": "PERFORMANCE", "de": "LEISTUNG", "fr": "PERFORMANCE" },
                  { "en": "QUALITY", "de": "QUALITAET", "fr": "QUALITE" } ] },
    { "id": "ds_lsfg_motion_detail", "menu": "framegen", "type": "cycle", "cycle": "lsfg_motion_detail", "requires": "lsfg_on",
      "label": { "en": "LSFG MOTION DETAIL", "de": "LSFG-BEWEGUNGSDETAIL", "fr": "DETAIL MOUVEMENT LSFG" },
      "labels": [ { "en": "FULL", "de": "VOLL", "fr": "COMPLET" },
                  { "en": "HALF", "de": "HALB", "fr": "MOITIE" },
                  { "en": "QUARTER", "de": "VIERTEL", "fr": "QUART" } ] }
  ]
})SWITCH_OVERRIDE";
}
