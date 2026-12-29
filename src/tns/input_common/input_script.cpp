// See input_script.hpp.

#include "input_script.hpp"

#include <revolution/WPAD.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

namespace tns {
namespace input_script {
namespace {

struct Button {
    std::string_view name;
    u32 classic; // of the Classic Controller
    u32 core;    // of the Wii Remote and the Nunchuk, 0 for none
};

constexpr Button kButtons[] = {
    {"a", WPAD_BUTTON_CL_A, WPAD_BUTTON_A},
    {"b", WPAD_BUTTON_CL_B, WPAD_BUTTON_B},
    {"x", WPAD_BUTTON_CL_X, WPAD_BUTTON_1},
    {"y", WPAD_BUTTON_CL_Y, WPAD_BUTTON_2},
    {"plus", WPAD_BUTTON_CL_PLUS, WPAD_BUTTON_PLUS},
    {"minus", WPAD_BUTTON_CL_MINUS, WPAD_BUTTON_MINUS},
    {"home", WPAD_BUTTON_CL_HOME, WPAD_BUTTON_HOME},
    {"l", WPAD_BUTTON_CL_L, WPAD_BUTTON_FS_C},
    {"r", WPAD_BUTTON_CL_R, WPAD_BUTTON_FS_Z},
    {"zl", WPAD_BUTTON_CL_ZL, 0},
    {"zr", WPAD_BUTTON_CL_ZR, 0},
    {"up", WPAD_BUTTON_CL_UP, WPAD_BUTTON_UP},
    {"down", WPAD_BUTTON_CL_DOWN, WPAD_BUTTON_DOWN},
    {"left", WPAD_BUTTON_CL_LEFT, WPAD_BUTTON_LEFT},
    {"right", WPAD_BUTTON_CL_RIGHT, WPAD_BUTTON_RIGHT},
};

struct Press {
    const Button* button;
    u32 start;
    u32 end;
};

const std::vector<Press>& getScript() {
    static const std::vector<Press> script = [] {
        std::vector<Press> presses;
        const char* env = std::getenv("TNS_INPUT_SCRIPT");
        std::string_view rest = env != nullptr ? env : "";
        while (!rest.empty()) {
            const std::string item(rest.substr(0, rest.find(',')));
            rest.remove_prefix(std::min(item.size() + 1, rest.size()));

            unsigned start = 0, held = 4;
            char name[8] = "";
            const Button* button = nullptr;
            if (std::sscanf(item.c_str(), "%u:%7[a-z]:%u", &start, name, &held) >= 2) {
                button = std::find_if(std::begin(kButtons), std::end(kButtons),
                                      [&](const Button& b) { return b.name == name; });
            }
            if (button == nullptr || button == std::end(kButtons)) {
                std::fprintf(stderr, "[tns] TNS_INPUT_SCRIPT: cannot read '%s'\n", item.c_str());
                continue;
            }
            presses.push_back({button, start, start + held});
        }
        return presses;
    }();
    return script;
}

} // namespace

void apply(KPADStatus& status) {
    static u32 s_read = 0;
    for (const Press& press : getScript()) {
        if (s_read >= press.start && s_read < press.end) {
            if (status.dev_type == WPAD_DEV_CLASSIC) {
                status.ex_status.cl.hold |= press.button->classic;
            } else {
                status.hold |= press.button->core;
            }
        }
    }
    s_read++;
}

} // namespace input_script
} // namespace tns
