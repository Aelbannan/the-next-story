// See input_aurora.hpp. This file only sees Aurora's headers.

#include "input_aurora.hpp"

#include "../../../include/tns/config.hpp"
#include "../ui/tns_ui.hpp"
#include "aurora_host.hpp"
#include "screenshot.hpp"

#include <aurora/input.hpp>
#include <aurora/pad.hpp>
#include <aurora/wpad.h>
#include <aurora/wpad.hpp>
#include <dolphin/pad.h>
#include <dolphin/vi.h>
#include <revolution/kpad.h>

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_scancode.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <optional>
#include <string_view>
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
//
// The Home button opens the settings, so it is not that of the Wii as well. A default of Aurora can only
// be replaced, hence one that never gives anything.
void bindGamepad() {
    const aurora::wpad::Controls& c = aurora::wpad::controls();
    aurora::pad::set_default_controller_bindings({
        bind(c.b, PhysicalInput::GamepadAxis{SDL_GAMEPAD_AXIS_RIGHT_TRIGGER}),
        bind(c.b, PhysicalInput::GamepadButton{SDL_GAMEPAD_BUTTON_EAST}),
        bind(c.shake, PhysicalInput::GamepadButton{SDL_GAMEPAD_BUTTON_LEFT_STICK}),
        bind(c.home, PhysicalInput::GamepadButton{SDL_GAMEPAD_BUTTON_GUIDE}, 0.0f),
        bind(c.cl.home, PhysicalInput::GamepadButton{SDL_GAMEPAD_BUTTON_GUIDE}, 0.0f),
    });
}

bool s_initialized = false;
std::optional<config::Controller> s_controller; // that the game sees

// To the game a change looks like plugging in another extension.
void updateController() {
    const config::Controller controller = config::get().controller;
    if (s_controller == controller) {
        return;
    }
    s_controller = controller;
    const bool isNunchuk = controller == config::Controller::Nunchuk;
    for (int32_t chan = 0; chan < WPAD_MAX_CONTROLLERS; chan++) {
        aurora_wpad_set_device(chan, isNunchuk ? WPAD_DEV_FREESTYLE : WPAD_DEV_CLASSIC);
    }
}

// --- The second player ---

config::Coop s_coop = config::Coop::Off; // that the ports are set up for
bool s_isKeyboardLent = false;           // to the second player
std::vector<aurora::input::SourceId> s_gamepads; // in the order in which they came
std::optional<config::CoopDevices> s_devices;    // that the ports have, with these gamepads

// All keys go to the second player, or come back. As in MonadoPC.
void lendKeyboard(bool isLent) {
    using aurora::pad::ProfileTarget;
    static aurora::pad::Profile s_ownKeys;
    const ProfileTarget first = ProfileTarget::keyboard(0);
    const ProfileTarget second = ProfileTarget::keyboard(1);
    if (isLent) {
        s_ownKeys = *aurora::pad::profile(first);
        std::vector<Binding> keys;
        for (ControlId control = 1; aurora::binding::describe_control(control) != nullptr; control++) {
            for (Binding& key : aurora::pad::bindings_for_control(first, control)) {
                keys.push_back(std::move(key));
            }
        }
        aurora::pad::reset_to_defaults(second);
        aurora::pad::set_default_keyboard_bindings(1, std::move(keys));
        aurora::pad::clear_bindings(first);
    } else {
        aurora::pad::clear_bindings(second);
        aurora::pad::reset_to_defaults(first);
        for (const auto& [control, keys] : s_ownKeys.bindings) {
            aurora::pad::set_binding(first, control, keys);
        }
    }
    s_isKeyboardLent = isLent;
}

// True if one came or went.
bool updateGamepads() {
    const size_t count = s_gamepads.size();
    const auto isGone = [](aurora::input::SourceId id) { return !aurora::pad::controller_identity(id).has_value(); };
    s_gamepads.erase(std::remove_if(s_gamepads.begin(), s_gamepads.end(), isGone), s_gamepads.end());
    bool hasChanged = s_gamepads.size() != count;
    for (const aurora::input::InputSource& source : aurora::input::sources()) {
        if (!isGone(source.id) && std::find(s_gamepads.begin(), s_gamepads.end(), source.id) == s_gamepads.end()) {
            s_gamepads.push_back(source.id);
            hasChanged = true;
        }
    }
    return hasChanged;
}

aurora::input::SourceId findGamepad(config::CoopDevice device) {
    const size_t index = device == config::CoopDevice::Gamepad2 ? 1 : 0;
    return device != config::CoopDevice::Keyboard && index < s_gamepads.size() ? s_gamepads[index] : 0;
}

// Port 1 belongs to the second player. Without the mode Aurora assigns the ports as ever.
void updatePlayers() {
    const config::Coop coop = config::get().coop;
    if (coop == config::Coop::Off) {
        if (s_coop != config::Coop::Off) {
            s_coop = coop;
            s_devices.reset();
            s_gamepads.clear();
            if (s_isKeyboardLent) {
                lendKeyboard(false);
            }
            aurora::pad::clear_port(1);
            aurora::pad::set_port_auto(0);
        }
        return;
    }
    if (s_coop == config::Coop::Off) {
        aurora_wpad_reconnect(1); // the game has switched it off (main.cpp)
    }
    s_coop = coop;
    const bool hasChanged = updateGamepads();
    const config::CoopDevices devices = config::getCoopDevices(config::get(), static_cast<int>(s_gamepads.size()));
    if (!hasChanged && s_devices && s_devices->first == devices.first && s_devices->second == devices.second) {
        return;
    }
    s_devices = devices;
    // Both first: a gamepad that changes hands would take the port of the other along
    aurora::pad::clear_port(0);
    aurora::pad::clear_port(1);
    const aurora::input::SourceId first = findGamepad(devices.first), second = findGamepad(devices.second);
    if (first != 0) {
        aurora::pad::set_port_controller(0, first);
    }
    if (second != 0) {
        aurora::pad::set_port_controller(1, second);
    }
    // Without a gamepad the first player keeps the keyboard
    const bool isLent = devices.second == config::CoopDevice::Keyboard && first != 0;
    if (s_isKeyboardLent != isLent) {
        lendKeyboard(isLent);
    }
}

struct Button {
    std::string_view name;
    ControlId classic;
    ControlId core; // with the Nunchuk; may be invalid
};

const std::array<Button, 15>& getButtons() {
    static const std::array<Button, 15> buttons = [] {
        const aurora::wpad::Controls& c = aurora::wpad::controls();
        constexpr ControlId none = aurora::binding::kInvalidControlId;
        return std::array<Button, 15>{{
            {"a", c.cl.a, c.a},          {"b", c.cl.b, c.b},          {"x", c.cl.x, c.one},
            {"y", c.cl.y, c.two},        {"plus", c.cl.plus, c.plus}, {"minus", c.cl.minus, c.minus},
            {"home", c.cl.home, c.home}, {"l", c.cl.l, c.fs.c},       {"r", c.cl.r, c.fs.z},
            {"zl", c.cl.zl, none},       {"zr", c.cl.zr, none},       {"up", c.cl.up, c.up},
            {"down", c.cl.down, c.down}, {"left", c.cl.left, c.left}, {"right", c.cl.right, c.right},
        }};
    }();
    return buttons;
}

struct PlayerOverride {
    Override input;
    bool hasChanged = false;
    aurora::binding::ProducerId producer = aurora::binding::kInvalidProducerId;
};
std::array<PlayerOverride, 2> s_overrides;

void updateOverride(int player) {
    PlayerOverride& entry = s_overrides[player];
    const Override& input = entry.input;
    const bool isEmpty = input.buttons.empty() && input.leftStick[0] == 0.0f &&
                         input.leftStick[1] == 0.0f && input.rightStick[0] == 0.0f &&
                         input.rightStick[1] == 0.0f;
    if (player == 1 && s_coop != config::Coop::Off && (entry.hasChanged || entry.producer != aurora::binding::kInvalidProducerId)) {
        const PADStatus neutral{};
        PADSetVirtualStatus(player, &neutral); // connects a controller also while nothing is held
    }
    if (isEmpty && !entry.hasChanged) {
        return;
    }
    entry.hasChanged = false;

    aurora::binding::State& state = aurora::pad::gameplay_state(player);
    if (entry.producer == aurora::binding::kInvalidProducerId) {
        entry.producer = state.add_producer();
    }
    const auto set = [&](ControlId control, float value) {
        if (control != aurora::binding::kInvalidControlId) {
            state.set_value(entry.producer, control, value);
        }
    };
    // Every frame, because Aurora forgets the values when something blocks the input
    for (const Button& button : getButtons()) {
        const bool isDown = std::find(input.buttons.begin(), input.buttons.end(), button.name) !=
                            input.buttons.end();
        set(button.classic, isDown ? 1.0f : 0.0f);
        set(button.core, isDown ? 1.0f : 0.0f);
    }
    const aurora::wpad::Controls& c = aurora::wpad::controls();
    set(c.cl.leftX, input.leftStick[0]);
    set(c.cl.leftY, input.leftStick[1]);
    set(c.fs.stickX, input.leftStick[0]);
    set(c.fs.stickY, input.leftStick[1]);
    set(c.cl.rightX, input.rightStick[0]);
    set(c.cl.rightY, input.rightStick[1]);
}

void toggleSettings() {
    ui::toggle();
    // At once, or the game gets what else is pressed in this frame. The other way round update() does it, so
    // that the game does not see the button that closed the window.
    if (s_initialized && ui::isOpen()) {
        PADBlockInput(true);
        // Aurora has sampled the controllers before it reports its events, so this frame's input is already there
        for (int32_t chan = 0; chan < WPAD_MAX_CONTROLLERS; chan++) {
            KPADStatus discarded;
            KPADRead(chan, &discarded, 1);
        }
    }
}

void handleHotkey(const SDL_KeyboardEvent& key) {
    if (key.repeat) {
        return;
    }
    if (key.scancode == SDL_SCANCODE_F1) {
        toggleSettings();
    } else if (key.scancode == SDL_SCANCODE_F9) {
        aurora_host::toggleRecording();
    } else if (key.scancode == SDL_SCANCODE_F11) {
        VISetWindowFullscreen(!VIGetWindowFullscreen());
    } else if (key.scancode == SDL_SCANCODE_F12) {
        screenshot::request();
    }
}

// ---------------------------------------------------------------------------
// The device that was used last
// ---------------------------------------------------------------------------

constexpr int kStickThreshold = 16000; // of 32767, well above the drift of a worn stick

bool s_isKeyboardLast = false; // though there is a gamepad

// Of the first player; 0 without one.
SDL_JoystickID getGamepad() {
    const aurora::input::SourceId source = aurora::pad::port_controller(0);
    return source != 0 ? aurora::input::gamepad_for_source(source) : 0;
}

// Whether the first player has this key for something in the game.
bool isFirstPlayersKey(SDL_Scancode scancode) {
    using aurora::pad::ProfileTarget;
    for (ControlId control = 1; aurora::binding::describe_control(control) != nullptr; control++) {
        for (const Binding& binding : aurora::pad::bindings_for_control(ProfileTarget::keyboard(0), control)) {
            const auto* key = binding.input.control.get_if<PhysicalInput::Key>();
            if (key != nullptr && key->scancode == scancode) {
                return true;
            }
        }
    }
    return false;
}

void noteDevice(const SDL_Event& event) {
    // With these a key is for the system, like Alt+Tab, though Tab alone is a button of the game
    constexpr SDL_Keymod kSystemModifiers = SDL_KMOD_ALT | SDL_KMOD_GUI;

    switch (event.type) {
    case SDL_EVENT_KEY_DOWN:
        if (!event.key.repeat && (event.key.mod & kSystemModifiers) == 0 &&
            isFirstPlayersKey(event.key.scancode)) {
            s_isKeyboardLast = true;
        }
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        // The Classic Controller has nothing on the mouse
        if (config::get().controller == config::Controller::Nunchuk && !ui::isOpen() && !s_isKeyboardLent) {
            s_isKeyboardLast = true;
        }
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        if (event.gbutton.which == getGamepad()) {
            s_isKeyboardLast = false;
        }
        break;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        if (std::abs(static_cast<int>(event.gaxis.value)) > kStickThreshold &&
            event.gaxis.which == getGamepad()) {
            s_isKeyboardLast = false;
        }
        break;
    default:
        break;
    }
}

} // namespace

Device getLastDevice() {
    const SDL_JoystickID gamepad = getGamepad();
    if (gamepad == 0) {
        s_isKeyboardLast = false; // a gamepad that is plugged in later counts at once
        return Device::Keyboard;
    }
    if (s_isKeyboardLast) {
        return Device::Keyboard;
    }
    switch (SDL_GetGamepadTypeForID(gamepad)) {
    case SDL_GAMEPAD_TYPE_PS3:
    case SDL_GAMEPAD_TYPE_PS4:
    case SDL_GAMEPAD_TYPE_PS5:
        return Device::PlayStation;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
        return Device::Switch;
    default:
        return Device::Xbox;
    }
}

void init() {
    if (s_initialized) {
        return;
    }
    s_initialized = true;

    bindKeyboard();
    bindGamepad();
    updateController();
}

void update() {
    if (!s_initialized) {
        return;
    }
    updateController();
    updatePlayers();
    // Aurora lets go of what is held, and does not report it again until it is pressed anew. This
    // also blocks test_rpc; kpad_aurora_bridge.cpp does the same for TNS_INPUT_SCRIPT.
    PADBlockInput(ui::isOpen());
    updateOverride(0);
    updateOverride(1);
}

void noteEvent(const SDL_Event& event) {
    noteDevice(event);
    if (event.type == SDL_EVENT_KEY_DOWN) {
        handleHotkey(event.key);
    } else if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN &&
               event.gbutton.button == SDL_GAMEPAD_BUTTON_GUIDE) {
        toggleSettings();
    }
}

bool isButton(const std::string& name) {
    const auto& buttons = getButtons();
    return std::any_of(buttons.begin(), buttons.end(),
                       [&](const Button& button) { return button.name == name; });
}

void setOverride(int player, const Override& input) {
    s_overrides[player].input = input;
    s_overrides[player].hasChanged = true;
}

std::string getDeviceName(int player) {
    std::string name;
    if (const aurora::input::SourceId gamepad = aurora::pad::port_controller(player)) {
        name = aurora::input::source_name(gamepad);
        if (name.empty()) {
            name = "Gamepad";
        }
    }
    if ((player == 1) == s_isKeyboardLent) {
        name += name.empty() ? "Keyboard" : " or keyboard";
    }
    if (name.empty() && s_overrides[player].producer != aurora::binding::kInvalidProducerId) {
        name = "Test input";
    }
    return name;
}

} // namespace input_aurora
} // namespace tns
