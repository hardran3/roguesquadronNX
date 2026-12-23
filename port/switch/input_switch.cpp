// SDL GameController -> N64 pad for player 1. With the controls-menu mod on, the shared bindings
// (roguesq_input.json) use the same Gamepad layout as upstream PC; menus keep Pad A = confirm, Pad B = back.
// With the mod off, buttons follow NX Options > Controls, whose defaults match the same Gamepad style.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <string>
#include <thread>

#include <SDL.h>
#include <switch.h>

#include "librecomp/mods.hpp"
#include "game/game_state.h"
#include "game/nav_sequencer.h"
#include "game/upstream_compat.h"
#include "input/input_bindings.h"
#include "input/input_host.h"
#include "input/rumble.h"
#include "input/touch_config.h"
#include "input/touch_input.h"
#include "input/touch_menu.h"
#include "nx_pad.h"
#include "nx_settings.h"
#include "recompinput/recompinput.h"
#include "ultramodern/input.hpp"

extern "C" volatile uint8_t* volatile g_recomp_rdram_for_wp_raw;

namespace {
    constexpr uint16_t N64_A = 0x8000;
    constexpr uint16_t N64_B = 0x4000;
    constexpr uint16_t N64_Z = 0x2000;
    constexpr uint16_t N64_START = 0x1000;
    constexpr uint16_t N64_DPAD_UP = 0x0800;
    constexpr uint16_t N64_DPAD_DOWN = 0x0400;
    constexpr uint16_t N64_DPAD_LEFT = 0x0200;
    constexpr uint16_t N64_DPAD_RIGHT = 0x0100;
    constexpr uint16_t N64_L = 0x0020;
    constexpr uint16_t N64_R = 0x0010;
    constexpr uint16_t N64_C_UP = 0x0008;
    constexpr uint16_t N64_C_DOWN = 0x0004;
    constexpr uint16_t N64_C_LEFT = 0x0002;
    constexpr uint16_t N64_C_RIGHT = 0x0001;

    constexpr float AXIS_MAX = 32767.0f;
    // Right-stick deflection that counts as a C-button press.
    constexpr float C_BUTTON_THRESHOLD = 0.5f;
    constexpr float STICK_DEADZONE = 0.1f;

    constexpr const char* kControlsMod = "controls-menu";

    std::atomic<SDL_GameController*> current_controller{nullptr};
    std::atomic_bool right_analog_suppressed{false};
    NxStartFilter start_filter;  // game thread only

    bool controls_bindings_on() {
        return recomp::mods::is_mod_enabled(kControlsMod);
    }

    // Same menu contexts as the shared PC input path (list/carousel/pause/wheel).
    rs64::touch::Context switch_menu_context() {
        const uint8_t* rd = (const uint8_t*)g_recomp_rdram_for_wp_raw;
        const bool paused = rd != nullptr && rs64::touch::read_paused(rd);
        const bool demo = rd != nullptr && rs64::touch::read_demo(rd);
        return rs64::touch::classify(g_active_overlay, rs64_state_current_id(), paused, demo);
    }

    bool menu_context_active(rs64::touch::Context ctx) {
        using rs64::touch::Context;
        return ctx == Context::ListMenu || ctx == Context::Carousel || ctx == Context::PauseMenu || ctx == Context::Wheel;
    }

    // Keep the shared host's controller pointer and pad list in sync, so its rebind capture and
    // device list see the Switch pad.
    void publish_controller(SDL_GameController* controller) {
        std::lock_guard<std::mutex> lk(rs64::app::g_bindings_mtx);
        rs64::app::controller = controller;
        auto& pads = rs64::app::g_pads;
        pads.erase(std::remove(pads.begin(), pads.end(), controller), pads.end());
        if (controller != nullptr) pads.push_back(controller);
    }

    float read_axis(SDL_GameController* controller, SDL_GameControllerAxis axis) {
        float value = SDL_GameControllerGetAxis(controller, axis) / AXIS_MAX;
        return std::fabs(value) < STICK_DEADZONE ? 0.0f : value;
    }

    NxPad read_controller(SDL_GameController* controller) {
        struct Binding { SDL_GameControllerButton button; uint32_t nx; };
        static constexpr Binding bindings[] = {
            {SDL_CONTROLLER_BUTTON_A, NX_A},
            {SDL_CONTROLLER_BUTTON_B, NX_B},
            {SDL_CONTROLLER_BUTTON_X, NX_X},
            {SDL_CONTROLLER_BUTTON_Y, NX_Y},
            {SDL_CONTROLLER_BUTTON_LEFTSHOULDER, NX_L},
            {SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, NX_R},
            {SDL_CONTROLLER_BUTTON_START, NX_PLUS},
            {SDL_CONTROLLER_BUTTON_BACK, NX_MINUS},
            {SDL_CONTROLLER_BUTTON_DPAD_UP, NX_UP},
            {SDL_CONTROLLER_BUTTON_DPAD_DOWN, NX_DOWN},
            {SDL_CONTROLLER_BUTTON_DPAD_LEFT, NX_LEFT},
            {SDL_CONTROLLER_BUTTON_DPAD_RIGHT, NX_RIGHT},
            {SDL_CONTROLLER_BUTTON_LEFTSTICK, NX_LSTICK},
            {SDL_CONTROLLER_BUTTON_RIGHTSTICK, NX_RSTICK},
        };
        NxPad pad;
        for (const Binding& binding : bindings) {
            if (SDL_GameControllerGetButton(controller, binding.button)) {
                pad.buttons |= binding.nx;
            }
        }
        // ZL/ZR are analog axes in SDL.
        if (read_axis(controller, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 0.5f) pad.buttons |= NX_ZL;
        if (read_axis(controller, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 0.5f) pad.buttons |= NX_ZR;
        // SDL's Y axes point down.
        pad.lx = read_axis(controller, SDL_CONTROLLER_AXIS_LEFTX);
        pad.ly = -read_axis(controller, SDL_CONTROLLER_AXIS_LEFTY);
        pad.rx = read_axis(controller, SDL_CONTROLLER_AXIS_RIGHTX);
        pad.ry = -read_axis(controller, SDL_CONTROLLER_AXIS_RIGHTY);
        return pad;
    }

    // Index = choice of the Map* settings (N64_BUTTONS in nx_settings.cpp); 0 is Nothing.
    constexpr uint16_t N64_BITS[] = {0, N64_A, N64_B, N64_Z, N64_L, N64_R, N64_START, N64_C_UP, N64_C_DOWN,
                                     N64_C_LEFT, N64_C_RIGHT, N64_DPAD_UP, N64_DPAD_DOWN, N64_DPAD_LEFT, N64_DPAD_RIGHT};

    uint16_t to_n64_buttons(const NxPad& pad) {
        struct Binding { uint32_t nx; nx::Setting setting; };
        static constexpr Binding bindings[] = {
            {NX_A, nx::Setting::MapA}, {NX_B, nx::Setting::MapB}, {NX_X, nx::Setting::MapX}, {NX_Y, nx::Setting::MapY},
            {NX_L, nx::Setting::MapL}, {NX_R, nx::Setting::MapR}, {NX_ZL, nx::Setting::MapZL}, {NX_ZR, nx::Setting::MapZR},
            {NX_PLUS, nx::Setting::MapPlus}, {NX_MINUS, nx::Setting::MapMinus}, {NX_UP, nx::Setting::MapUp},
            {NX_DOWN, nx::Setting::MapDown}, {NX_LEFT, nx::Setting::MapLeft}, {NX_RIGHT, nx::Setting::MapRight},
            {NX_LSTICK, nx::Setting::MapLStick}, {NX_RSTICK, nx::Setting::MapRStick},
        };
        uint16_t buttons = 0;
        for (const Binding& binding : bindings) {
            if (pad.buttons & binding.nx) {
                const int choice = nx::get(binding.setting);
                if (choice > 0 && choice < static_cast<int>(sizeof(N64_BITS) / sizeof(N64_BITS[0]))) {
                    buttons |= N64_BITS[choice];
                }
            }
        }
        const int stick = nx::get(nx::Setting::RightStick);  // 0 C buttons, 1 D-pad, 2 nothing
        if (stick < 2) {
            const bool c = stick == 0;
            if (pad.rx < -C_BUTTON_THRESHOLD) buttons |= c ? N64_C_LEFT : N64_DPAD_LEFT;
            if (pad.rx > C_BUTTON_THRESHOLD) buttons |= c ? N64_C_RIGHT : N64_DPAD_RIGHT;
            if (pad.ry > C_BUTTON_THRESHOLD) buttons |= c ? N64_C_UP : N64_DPAD_UP;
            if (pad.ry < -C_BUTTON_THRESHOLD) buttons |= c ? N64_C_DOWN : N64_DPAD_DOWN;
        }
        return buttons;
    }

    // The pad as the game sees it: neutral while the NX Options menu owns it.
    bool read_game_pad(NxPad* pad) {
        const bool connected = cvnx_read_pad(pad);
        if (cvnx_menu_owns_pad()) {
            *pad = NxPad{};
        }
        return connected;
    }
}

// GYRO STEERING: the six-axis sensor (handheld console, Pro Controller, or right Joy-Con of a pair) drives the flight stick.
// The sensor frame is x screen-right, y screen-up, z out of the face; acceleration is gravity's direction in g, angular
// velocity is turns a second (right-hand rule). The shared tilt and steering math expects the phone's frame (x up, -y right)
// and "up" acceleration, so the axes are mapped here before they go to rs64::touch::gyro_steer.
namespace {
    struct SwitchGyro {
        HidSixAxisSensorHandle handles[4] = {};
        bool handle_ok[4] = {};
        bool handles_ready = false;
        bool inited = false;
        bool enabled = false;
        bool started = false;
        const HidSixAxisSensorHandle* active = nullptr;
        uint64_t last_sample = 0;
        uint64_t last_ms = 0;
        float roll = 0.0f;
        bool roll_valid = false;
        float roll_rate = 0.0f;
        float pitch_rate = 0.0f;
        bool no_sensor_logged = false;
    };
    SwitchGyro s_gyro;

    void gyro_stop() {
        if (!s_gyro.started) return;
        for (int i = 0; i < 4; ++i) {
            if (s_gyro.handle_ok[i]) hidStopSixAxisSensor(s_gyro.handles[i]);
        }
        s_gyro.started = false;
        s_gyro.active = nullptr;
        s_gyro.last_sample = 0;
        s_gyro.roll_valid = false;
        s_gyro.roll_rate = 0.0f;
        s_gyro.pitch_rate = 0.0f;
    }

    void gyro_start() {
        if (s_gyro.started) return;
        if (!s_gyro.inited) {
            s_gyro.inited = R_SUCCEEDED(hidInitialize());
        }
        if (!s_gyro.handles_ready) {
            s_gyro.handle_ok[0] = R_SUCCEEDED(hidGetSixAxisSensorHandles(&s_gyro.handles[0], 1, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld));
            s_gyro.handle_ok[1] = R_SUCCEEDED(hidGetSixAxisSensorHandles(&s_gyro.handles[1], 1, HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey));
            const bool dual = R_SUCCEEDED(hidGetSixAxisSensorHandles(&s_gyro.handles[2], 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual));
            s_gyro.handle_ok[2] = dual;
            s_gyro.handle_ok[3] = dual;
            s_gyro.handles_ready = true;
        }
        bool any = false;
        for (int i = 0; i < 4; ++i) {
            if (!s_gyro.handle_ok[i]) continue;
            if (R_SUCCEEDED(hidStartSixAxisSensor(s_gyro.handles[i]))) any = true;
        }
        s_gyro.started = any;
        s_gyro.active = nullptr;
        s_gyro.last_sample = 0;
        s_gyro.no_sensor_logged = false;
        fprintf(stderr, "[gyro] sensor on (handheld=%d pro=%d joycon=%d)\n", s_gyro.handle_ok[0], s_gyro.handle_ok[1], s_gyro.handle_ok[2]);
    }

    const HidSixAxisSensorHandle* gyro_current_handle() {
        if (hidGetNpadStyleSet(HidNpadIdType_Handheld) & HidNpadStyleTag_NpadHandheld) return &s_gyro.handles[0];
        const u32 style = hidGetNpadStyleSet(HidNpadIdType_No1);
        if (style & HidNpadStyleTag_NpadFullKey) return &s_gyro.handles[1];
        if (style & HidNpadStyleTag_NpadJoyDual) return &s_gyro.handles[3];
        return nullptr;
    }

    // Runs on the game thread. Opens and reads the sensor only while the GYRO STEERING toggle is on.
    void gyro_sync() {
        const bool want = rs64::touch::gyro_enabled();
        if (!want) {
            if (s_gyro.enabled) {
                gyro_stop();
                s_gyro.enabled = false;
                fprintf(stderr, "[gyro] sensor off\n");
            }
            return;
        }
        if (!s_gyro.enabled) {
            s_gyro.enabled = true;
            gyro_start();
        }
        if (!s_gyro.started) return;
        const HidSixAxisSensorHandle* handle = gyro_current_handle();
        if (handle == nullptr) {
            s_gyro.active = nullptr;
            s_gyro.roll_valid = false;
            s_gyro.roll_rate = 0.0f;
            s_gyro.pitch_rate = 0.0f;
            if (!s_gyro.no_sensor_logged) {
                s_gyro.no_sensor_logged = true;
                fprintf(stderr, "[gyro] no controller sensor\n");
            }
            return;
        }
        if (handle != s_gyro.active) {
            s_gyro.active = handle;
            s_gyro.last_sample = 0;
            s_gyro.roll = 0.0f;
            s_gyro.roll_valid = false;
        }
        HidSixAxisSensorState states[16];
        const size_t n = hidGetSixAxisSensorStates(*handle, states, 16);
        if (n == 0) return;
        const HidSixAxisSensorState* latest = &states[0];
        for (size_t i = 1; i < n; ++i) {
            if (states[i].sampling_number > latest->sampling_number) latest = &states[i];
        }
        if (latest->sampling_number == s_gyro.last_sample) return;
        const uint64_t now_ms = SDL_GetTicks64();
        float dt = s_gyro.last_sample == 0 ? 0.016f : (float)(now_ms - s_gyro.last_ms) / 1000.0f;
        dt = std::clamp(dt, 0.001f, 0.1f);
        s_gyro.last_sample = latest->sampling_number;
        s_gyro.last_ms = now_ms;
        float roll = 0.0f;
        const bool valid = rs64::touch::tilt_angles(-latest->acceleration.y, latest->acceleration.x, -latest->acceleration.z, false, &roll);
        if (s_gyro.roll_valid) {
            const float alpha = 1.0f - std::exp(-dt / 0.035f);
            s_gyro.roll += (roll - s_gyro.roll) * alpha;
        } else {
            s_gyro.roll = roll;
        }
        s_gyro.roll_valid = valid;
        constexpr float kTurnsToRad = 6.2831853f;
        const float wx = latest->angular_velocity.x * kTurnsToRad;
        const float wz = latest->angular_velocity.z * kTurnsToRad;
        s_gyro.roll_rate = -wz;
        s_gyro.pitch_rate = -wx;
    }

    // Flight gyro steering; keeps the pad stick when it deflects more.
    void gyro_steer_stick(float* x, float* y) {
        if (!s_gyro.enabled || s_gyro.active == nullptr) return;
        if (!s_gyro.roll_valid && s_gyro.roll_rate == 0.0f && s_gyro.pitch_rate == 0.0f) return;
        float gx = 0.0f, gy = 0.0f;
        rs64::touch::gyro_steer(s_gyro.roll, s_gyro.roll_valid, s_gyro.roll_rate, s_gyro.pitch_rate, rs64::touch::shared_config(), &gx, &gy);
        if ((gx * gx + gy * gy) > (*x * *x + *y * *y)) {
            *x = gx;
            *y = gy;
        }
    }
}

// RUMBLE: the shared rumble thread works out the low (heavy) and high (light) strengths; drive the pad motor
// through libnx HID directly (handheld Joy-Con, Pro Controller or Joy-Con pair). SDL2's Switch rumble was not felt.
namespace {
    struct SwitchRumble {
        // 0 = handheld, 1 = Pro Controller, 2 = Joy-Con pair.
        HidVibrationDeviceHandle handles[3][2] = {};
        int handle_count[3] = {0, 0, 0};
        bool ok[3] = {false, false, false};
        bool ready = false;
        int active_device = -1;
        bool sent_on = false;
        bool logged = false;
        float last_lo = -1.0f;
        float last_hi = -1.0f;
        std::mutex mtx;
    };
    SwitchRumble s_rumble;

    bool rumble_init() {
        if (s_rumble.ready) return s_rumble.ok[0] || s_rumble.ok[1] || s_rumble.ok[2];
        hidInitialize();
        s_rumble.handle_count[0] = 2;
        s_rumble.ok[0] = R_SUCCEEDED(hidInitializeVibrationDevices(s_rumble.handles[0], 2, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld));
        s_rumble.handle_count[1] = 2;
        s_rumble.ok[1] = R_SUCCEEDED(hidInitializeVibrationDevices(s_rumble.handles[1], 2, HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey));
        s_rumble.handle_count[2] = 2;
        s_rumble.ok[2] = R_SUCCEEDED(hidInitializeVibrationDevices(s_rumble.handles[2], 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual));
        s_rumble.ready = true;
        if (!s_rumble.ok[0] && !s_rumble.ok[1] && !s_rumble.ok[2]) {
            fprintf(stderr, "[rumble] no vibration device\n");
        }
        return s_rumble.ok[0] || s_rumble.ok[1] || s_rumble.ok[2];
    }

    int rumble_device() {
        if (s_rumble.ok[0] && (hidGetNpadStyleSet(HidNpadIdType_Handheld) & HidNpadStyleTag_NpadHandheld)) return 0;
        const u32 style = hidGetNpadStyleSet(HidNpadIdType_No1);
        if (s_rumble.ok[1] && (style & HidNpadStyleTag_NpadFullKey)) return 1;
        if (s_rumble.ok[2] && (style & HidNpadStyleTag_NpadJoyDual)) return 2;
        return -1;
    }

    void rumble_send(int device, float lo, float hi, bool on) {
        HidVibrationValue value{};
        value.freq_low = 160.0f;
        value.freq_high = 320.0f;
        if (on) {
            value.amp_low = std::clamp(lo, 0.0f, 1.0f);
            value.amp_high = std::clamp(hi, 0.0f, 1.0f);
        }
        HidVibrationValue values[2] = {value, value};
        hidSendVibrationValues(s_rumble.handles[device], values, s_rumble.handle_count[device]);
    }
}

// Called by the shared rumble thread on each 16 ms tick (lo = heavy motor, hi = light motor).
extern "C" void rs64_switch_rumble(float lo, float hi, bool on) {
    std::lock_guard<std::mutex> lk(s_rumble.mtx);
    if (!on) {
        if (s_rumble.sent_on && s_rumble.active_device >= 0) rumble_send(s_rumble.active_device, 0.0f, 0.0f, false);
        s_rumble.sent_on = false;
        s_rumble.active_device = -1;
        s_rumble.last_lo = -1.0f;
        s_rumble.last_hi = -1.0f;
        return;
    }
    if (!rumble_init()) return;
    const int device = rumble_device();
    if (device < 0) {
        if (s_rumble.sent_on && s_rumble.active_device >= 0) rumble_send(s_rumble.active_device, 0.0f, 0.0f, false);
        s_rumble.sent_on = false;
        s_rumble.active_device = -1;
        s_rumble.last_lo = -1.0f;
        s_rumble.last_hi = -1.0f;
        return;
    }
    if (s_rumble.active_device != device) {
        if (s_rumble.sent_on && s_rumble.active_device >= 0) rumble_send(s_rumble.active_device, 0.0f, 0.0f, false);
        s_rumble.active_device = device;
        s_rumble.last_lo = -1.0f;
        s_rumble.last_hi = -1.0f;
    }
    if (!s_rumble.logged) {
        s_rumble.logged = true;
        fprintf(stderr, "[rumble] motor on (device %d)\n", device);
    }
    // Send on the first tick and when the strength moves; hold the last value in between.
    if (!s_rumble.sent_on || std::fabs(lo - s_rumble.last_lo) > 0.01f || std::fabs(hi - s_rumble.last_hi) > 0.01f) {
        rumble_send(device, lo, hi, true);
        s_rumble.last_lo = lo;
        s_rumble.last_hi = hi;
    }
    s_rumble.sent_on = true;
}

#ifdef CVNX_REMOTE
bool cvnx_remote_apply(NxPad* pad);
#endif

bool cvnx_read_pad(NxPad* pad) {
    *pad = NxPad{};
    SDL_GameController* controller = current_controller.load();
    bool connected = controller != nullptr;
    if (connected) {
        *pad = read_controller(controller);
    }
#ifdef CVNX_REMOTE
    connected = cvnx_remote_apply(pad) || connected;
#endif
    return connected;
}

// Called once after mods and menus are configured: load roguesq_input.json into the shared bindings.
extern "C" void cvnx_switch_input_init() {
    {
        std::lock_guard<std::mutex> lk(rs64::app::g_bindings_mtx);
        rs64::input::Bindings b = rs64::input::default_bindings();
        rs64::input::load_bindings(b, rs64::input::default_config_path());
        rs64::app::g_bindings = b;
        rs64::app::g_report_rumble_pak.store(b.rumble.enabled);
    }
    SDL_GameController* controller = current_controller.load();
    if (controller != nullptr) {
        publish_controller(controller);
        rs64::app::set_last_device(rs64::input::Device::Gamepad);
    }
    // One rumble thread for the session: turns the game's Rumble Pak pulses and craft state into pad vibration.
    static bool s_rumble_thread = false;
    if (!s_rumble_thread) {
        s_rumble_thread = true;
        std::thread(rs64::app::rumble_thread_main).detach();
    }
}

// Called on the main thread, which owns the SDL event queue.
void cvnx_input_handle_event(const SDL_Event& event) {
    if (event.type == SDL_CONTROLLERDEVICEADDED && current_controller.load() == nullptr) {
        SDL_GameController* controller = SDL_GameControllerOpen(event.cdevice.which);
        current_controller.store(controller);
        if (controller != nullptr) {
            publish_controller(controller);
            rs64::app::set_last_device(rs64::input::Device::Gamepad);
        }
    }
    else if (event.type == SDL_CONTROLLERDEVICEREMOVED) {
        SDL_GameController* controller = current_controller.load();
        if (controller != nullptr &&
            SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controller)) == event.cdevice.which) {
            // ponytail: the handle is dropped, not closed, because the game thread may be reading it.
            current_controller.store(nullptr);
            publish_controller(nullptr);
        }
    }
    else if (event.type == SDL_CONTROLLERBUTTONDOWN) {
        rs64::app::set_last_device(rs64::input::Device::Gamepad);
    }
    else if (event.type == SDL_KEYDOWN) {
        rs64::app::set_last_device(rs64::input::Device::Keyboard);
    }
}

bool cvnx_get_input(int controller_num, uint16_t* buttons, float* x, float* y) {
    if (controller_num != 0) {
        return false;
    }
    NxPad pad;
    const bool connected = read_game_pad(&pad);
    SDL_GameController* controller = current_controller.load();

    gyro_sync();

    if (cvnx_menu_owns_pad()) {
        *buttons = 0;
        *x = 0.0f;
        *y = 0.0f;
        return connected;
    }

    // Boot-target automation drives controller 0: the nav sequencer owns input while its sequence runs.
    {
        uint16_t nav_buttons = 0;
        float nav_x = 0.0f, nav_y = 0.0f;
        if (rs64_nav_consume(&nav_buttons, &nav_x, &nav_y)) {
            *buttons = nav_buttons;
            *x = nav_x;
            *y = nav_y;
            return connected;
        }
    }

    const rs64::touch::Context menu_ctx = switch_menu_context();
    const bool in_menu = menu_context_active(menu_ctx);

    if (controls_bindings_on() && controller != nullptr) {
        const uint32_t raw_buttons = pad.buttons;
        const uint32_t filtered = start_filter.apply(raw_buttons, SDL_GetTicks64());
        uint16_t btn = 0;
        float px = 0.0f, py = 0.0f;
        bool inv_x = false, inv_y = false;
        {
            std::lock_guard<std::mutex> lk(rs64::app::g_bindings_mtx);
            rs64::input::RawState st;
            st.pad = controller;
            const std::string& device = rs64::app::g_bindings.input_device;
            if (!device.empty()) rs64::input::lock_device(st, device, controller);
            rs64::input::resolve(rs64::app::g_bindings, st, &btn, &px, &py);
            inv_x = rs64::app::g_bindings.flight_invert_x;
            inv_y = rs64::app::g_bindings.flight_invert_y;
        }
        if (!in_menu && menu_ctx == rs64::touch::Context::Flight) gyro_steer_stick(&px, &py);
        if (inv_x) px = -px;
        if (inv_y) py = -py;
        // Menus keep Pad A = confirm, Pad B = back like the PC Gamepad layout.
        if (in_menu) {
            rs64::input::RawState mst;
            mst.pad = controller;
            btn = rs64::input::menu_buttons(btn, rs64::input::menu_fixed_mask(mst, menu_ctx == rs64::touch::Context::PauseMenu));
        }
        // Keep the NX Options combo rule: Minus + Plus opens NX Options and never pauses the game.
        if ((raw_buttons & NX_PLUS) && !(filtered & NX_PLUS)) btn &= ~N64_START;
        if (!(raw_buttons & NX_PLUS) && (filtered & NX_PLUS)) btn |= N64_START;
        *buttons = btn;
        *x = px;
        *y = py;
        return connected;
    }

    pad.buttons = start_filter.apply(pad.buttons, SDL_GetTicks64());
    uint16_t btn = to_n64_buttons(pad);
    if (in_menu && controller != nullptr) {
        rs64::input::RawState mst;
        mst.pad = controller;
        btn = rs64::input::menu_buttons(btn, rs64::input::menu_fixed_mask(mst, menu_ctx == rs64::touch::Context::PauseMenu));
    }
    *buttons = btn;
    *x = pad.lx;
    *y = pad.ly;
    if (!in_menu && menu_ctx == rs64::touch::Context::Flight) gyro_steer_stick(x, y);
    return connected;
}

ultramodern::input::connected_device_info_t cvnx_get_connected_device_info(int controller_num) {
    if (controller_num == 0) {
        // Rogue Squadron saves to the cartridge EEPROM; the Rumble Pak gives rumble when RUMBLE is on.
        const auto pak = rs64::app::g_report_rumble_pak.load() ? ultramodern::input::Pak::RumblePak : ultramodern::input::Pak::None;
        return {ultramodern::input::Device::Controller, pak};
    }
    return {ultramodern::input::Device::None, ultramodern::input::Pak::None};
}

// The main thread pumps SDL events every millisecond, so controller state is already fresh.
void recompinput::poll_inputs() {}

void recompinput::set_rumble(int controller_num, bool on) {
    rs64::rumble::motor(controller_num, on);
}

void recompinput::get_gyro_deltas(int, float* x, float* y) {
    *x = 0.0f;
    *y = 0.0f;
}

void recompinput::get_mouse_deltas(float* x, float* y) {
    *x = 0.0f;
    *y = 0.0f;
}

void recompinput::get_right_analog(int controller_num, float* x, float* y) {
    NxPad pad;
    if (controller_num != 0 || right_analog_suppressed.load() || !read_game_pad(&pad)) {
        *x = 0.0f;
        *y = 0.0f;
        return;
    }
    *x = pad.rx;
    *y = pad.ry;
}

void recompinput::set_right_analog_suppressed(bool suppressed) {
    right_analog_suppressed.store(suppressed);
}

bool recompinput::game_input_disabled() {
    return false;
}
