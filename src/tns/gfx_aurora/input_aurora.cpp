// See input_aurora.hpp. This file only sees Aurora's headers.

#include "input_aurora.hpp"

#include "../../../include/tns/config.hpp"
#include "screenshot.hpp"

#include <aurora/pad.hpp>
#include <aurora/wpad.h>
#include <aurora/wpad.hpp>
#include <dolphin/vi.h>

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_scancode.h>

#include <utility>
#include <vector>

namespace tns {
namespace input_aurora {
namespace {

using aurora::binding::Binding;
using aurora::binding::ControlId;
using aurora::binding::PhysicalInput;

template <typename Input>
Binding bind(ControlId target, Input input, float scale = 1.0f) {
    Binding binding;
    binding.input.control = input;
    binding.target = target;
    binding.scale = scale;
    return binding;
}

Binding bindKey(ControlId target, SDL_Scancode key, float scale = 1.0f) {
    return bind(target, PhysicalInput::Key{key}, scale);
}

// Aurora has no keys for the Classic Controller. For the Wii Remote it has others, and a control that
// is listed here loses them.
void bindKeyboard() {
    const aurora::wpad::Controls& c = aurora::wpad::controls();
    const auto& cl = c.cl;
    const auto& fs = c.fs;

    std::vector<Binding> keys = {
        bindKey(cl.up, SDL_SCANCODE_UP),
        bindKey(cl.down, SDL_SCANCODE_DOWN),
        bindKey(cl.left, SDL_SCANCODE_LEFT),
        bindKey(cl.right, SDL_SCANCODE_RIGHT),
        bindKey(cl.leftY, SDL_SCANCODE_W, 1.0f),
        bindKey(cl.leftY, SDL_SCANCODE_S, -1.0f),
        bindKey(cl.leftX, SDL_SCANCODE_A, -1.0f),
        bindKey(cl.leftX, SDL_SCANCODE_D, 1.0f),
        bindKey(cl.rightY, SDL_SCANCODE_I, 1.0f),
        bindKey(cl.rightY, SDL_SCANCODE_K, -1.0f),
        bindKey(cl.rightX, SDL_SCANCODE_J, -1.0f),
        bindKey(cl.rightX, SDL_SCANCODE_L, 1.0f),
        bindKey(cl.a, SDL_SCANCODE_RETURN),
        bindKey(cl.a, SDL_SCANCODE_Z),
        bindKey(cl.b, SDL_SCANCODE_ESCAPE),
        bindKey(cl.b, SDL_SCANCODE_X),
        bindKey(cl.x, SDL_SCANCODE_C),
        bindKey(cl.y, SDL_SCANCODE_V),
        bindKey(cl.l, SDL_SCANCODE_Q),
        bindKey(cl.triggerL, SDL_SCANCODE_Q),
        bindKey(cl.r, SDL_SCANCODE_E),
        bindKey(cl.triggerR, SDL_SCANCODE_E),
        bindKey(cl.zl, SDL_SCANCODE_1),
        bindKey(cl.zr, SDL_SCANCODE_3),
        bindKey(cl.plus, SDL_SCANCODE_SPACE),
        bindKey(cl.plus, SDL_SCANCODE_TAB),
        bindKey(cl.minus, SDL_SCANCODE_MINUS),
        bindKey(cl.minus, SDL_SCANCODE_LSHIFT),
        bindKey(cl.home, SDL_SCANCODE_BACKSPACE),

        // The +Control Pad, the stick and HOME of these are Aurora's
        bindKey(c.a, SDL_SCANCODE_RETURN),
        bindKey(c.a, SDL_SCANCODE_Z),
        bind(c.a, PhysicalInput::MouseButton{SDL_BUTTON_LEFT}),
        bindKey(c.b, SDL_SCANCODE_ESCAPE),
        bindKey(c.b, SDL_SCANCODE_X),
        bind(c.b, PhysicalInput::MouseButton{SDL_BUTTON_RIGHT}),
        bindKey(c.one, SDL_SCANCODE_C),
        bindKey(c.two, SDL_SCANCODE_V),
        bindKey(fs.c, SDL_SCANCODE_Q),
        bindKey(fs.z, SDL_SCANCODE_E),
        bindKey(c.plus, SDL_SCANCODE_SPACE),
        bindKey(c.plus, SDL_SCANCODE_TAB),
        bindKey(c.minus, SDL_SCANCODE_MINUS),
        bindKey(c.minus, SDL_SCANCODE_LSHIFT),
        bindKey(c.shake, SDL_SCANCODE_F),
        bind(c.shake, PhysicalInput::MouseButton{SDL_BUTTON_MIDDLE}),
        bindKey(fs.shake, SDL_SCANCODE_G),
    };
    aurora::pad::set_default_keyboard_bindings(0, std::move(keys));
}

// Aurora's gamepad bindings fit, but for the Wii Remote the right button only shakes it. The menus go
// back with B, which people expect there.
void bindGamepad() {
    const aurora::wpad::Controls& c = aurora::wpad::controls();
    aurora::pad::set_default_controller_bindings({
        bind(c.b, PhysicalInput::GamepadAxis{SDL_GAMEPAD_AXIS_RIGHT_TRIGGER}),
        bind(c.b, PhysicalInput::GamepadButton{SDL_GAMEPAD_BUTTON_EAST}),
        bind(c.shake, PhysicalInput::GamepadButton{SDL_GAMEPAD_BUTTON_LEFT_STICK}),
    });
}

} // namespace

void init() {
    static bool s_initialized = false;
    if (s_initialized) {
        return;
    }
    s_initialized = true;

    bindKeyboard();
    bindGamepad();
    const bool isNunchuk = config::get().controller == config::Controller::Nunchuk;
    const uint32_t device = isNunchuk ? WPAD_DEV_FREESTYLE : WPAD_DEV_CLASSIC;
    for (int32_t chan = 0; chan < WPAD_MAX_CONTROLLERS; chan++) {
        aurora_wpad_set_device(chan, device);
    }
}

void handleHotkey(const SDL_KeyboardEvent& key) {
    if (key.repeat) {
        return;
    }
    if (key.scancode == SDL_SCANCODE_F11) {
        VISetWindowFullscreen(!VIGetWindowFullscreen());
    } else if (key.scancode == SDL_SCANCODE_F12) {
        screenshot::request();
    }
}

} // namespace input_aurora
} // namespace tns
