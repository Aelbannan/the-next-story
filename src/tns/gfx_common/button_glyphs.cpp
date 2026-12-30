// See button_glyphs.hpp.
//
// Everything is a signed distance to an edge, in parts of a cell: negative inside. That gives smooth edges at any
// size without more samples.

#include "button_glyphs.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>
#include <utility>

namespace tns {
namespace button_glyphs {
namespace {

constexpr uint32_t CELL_SIZE = 128; // pixels, about the height of a button on a 4K screen
constexpr float PI = 3.14159265f;

struct Color {
    float r, g, b; // from 0 to 255
};
constexpr Color BLACK = {0.0f, 0.0f, 0.0f};
constexpr Color WHITE = {255.0f, 255.0f, 255.0f};
constexpr Color DARK = {34.0f, 36.0f, 42.0f};
constexpr Color LIGHT = {236.0f, 238.0f, 242.0f};
constexpr Color GRAY = {92.0f, 96.0f, 106.0f};

struct Point {
    float x, y; // to the right and down
};

// ---------------------------------------------------------------------------
// Shapes. The cell is from 0 to 1.
// ---------------------------------------------------------------------------

float getDistanceToLine(Point p, Point a, Point b) {
    const Point ab = {b.x - a.x, b.y - a.y};
    const Point ap = {p.x - a.x, p.y - a.y};
    const float length = ab.x * ab.x + ab.y * ab.y;
    const float t = length > 0.0f ? std::clamp((ap.x * ab.x + ap.y * ab.y) / length, 0.0f, 1.0f) : 0.0f;
    return std::hypot(ap.x - ab.x * t, ap.y - ab.y * t);
}

// A box with round corners: one radius for the upper two, one for the lower two.
struct Box {
    Point center;
    Point half; // of its size
    float topRadius, bottomRadius;

    float getDistance(Point p) const {
        const float radius = p.y < center.y ? topRadius : bottomRadius;
        const float x = std::abs(p.x - center.x) - half.x + radius;
        const float y = std::abs(p.y - center.y) - half.y + radius;
        return std::min(std::max(x, y), 0.0f) + std::hypot(std::max(x, 0.0f), std::max(y, 0.0f)) - radius;
    }
};

constexpr Box ROUND = {{0.5f, 0.5f}, {0.43f, 0.43f}, 0.43f, 0.43f};
constexpr Box SHOULDER = {{0.5f, 0.5f}, {0.46f, 0.30f}, 0.22f, 0.12f};
constexpr Box TRIGGER = {{0.5f, 0.5f}, {0.42f, 0.41f}, 0.32f, 0.12f};
constexpr Box KEY = {{0.5f, 0.5f}, {0.43f, 0.43f}, 0.12f, 0.12f};

// ---------------------------------------------------------------------------
// Labels, drawn as lines
// ---------------------------------------------------------------------------

struct Line {
    Point a, b;
};

struct Label {
    std::vector<Line> lines;
    float width = 0.0f, height = 1.0f;
    float thickness = 0.19f; // of the lines, in the same unit

    void addPath(std::initializer_list<Point> points) {
        for (auto next = points.begin() + 1; next < points.end(); ++next) {
            lines.push_back({*(next - 1), *next});
        }
    }
    // Part of an ellipse, in degrees. 0 is on the right and 90 at the bottom.
    void addArc(Point center, Point radius, float from, float to) {
        const int count = std::max(1, static_cast<int>(std::abs(to - from) / 6.0f));
        const auto get = [&](int step) {
            const float angle =
                (from + (to - from) * static_cast<float>(step) / static_cast<float>(count)) * PI / 180.0f;
            return Point{center.x + radius.x * std::cos(angle), center.y + radius.y * std::sin(angle)};
        };
        for (int step = 0; step < count; step++) {
            lines.push_back({get(step), get(step + 1)});
        }
    }
};

// A capital letter or a digit, with a height of 1.
Label makeLetter(char letter) {
    Label out;
    const auto setWidth = [&](float width) { out.width = width; };
    switch (letter) {
    case 'A':
        setWidth(0.76f);
        out.addPath({{0.0f, 1.0f}, {0.38f, 0.0f}, {0.76f, 1.0f}});
        out.addPath({{0.14f, 0.66f}, {0.62f, 0.66f}});
        break;
    case 'B':
        setWidth(0.62f);
        out.addPath({{0.34f, 0.48f}, {0.0f, 0.48f}, {0.0f, 0.0f}, {0.34f, 0.0f}});
        out.addArc({0.34f, 0.24f}, {0.23f, 0.24f}, -90.0f, 90.0f);
        out.addPath({{0.0f, 0.48f}, {0.0f, 1.0f}, {0.36f, 1.0f}});
        out.addArc({0.36f, 0.74f}, {0.26f, 0.26f}, -90.0f, 90.0f);
        break;
    case 'C':
        setWidth(0.72f);
        out.addArc({0.42f, 0.5f}, {0.42f, 0.5f}, -45.0f, -315.0f);
        break;
    case 'D':
        setWidth(0.68f);
        out.addPath({{0.28f, 0.0f}, {0.0f, 0.0f}, {0.0f, 1.0f}, {0.28f, 1.0f}});
        out.addArc({0.28f, 0.5f}, {0.40f, 0.5f}, -90.0f, 90.0f);
        break;
    case 'E':
        setWidth(0.52f);
        out.addPath({{0.52f, 0.0f}, {0.0f, 0.0f}, {0.0f, 1.0f}, {0.52f, 1.0f}});
        out.addPath({{0.0f, 0.49f}, {0.44f, 0.49f}});
        break;
    case 'L':
        setWidth(0.5f);
        out.addPath({{0.0f, 0.0f}, {0.0f, 1.0f}, {0.5f, 1.0f}});
        break;
    case 'Q':
        setWidth(0.88f);
        out.addArc({0.44f, 0.5f}, {0.44f, 0.5f}, 0.0f, 360.0f);
        out.addPath({{0.54f, 0.72f}, {0.86f, 1.04f}});
        break;
    case 'R':
        setWidth(0.62f);
        out.addPath({{0.0f, 1.0f}, {0.0f, 0.0f}, {0.34f, 0.0f}});
        out.addArc({0.34f, 0.27f}, {0.26f, 0.27f}, -90.0f, 90.0f);
        out.addPath({{0.0f, 0.54f}, {0.34f, 0.54f}, {0.62f, 1.0f}});
        break;
    case 'S':
        setWidth(0.58f);
        out.addArc({0.29f, 0.24f}, {0.27f, 0.24f}, -35.0f, -270.0f);
        out.addArc({0.29f, 0.74f}, {0.29f, 0.26f}, -90.0f, 145.0f);
        break;
    case 'T':
        setWidth(0.68f);
        out.addPath({{0.0f, 0.0f}, {0.68f, 0.0f}});
        out.addPath({{0.34f, 0.0f}, {0.34f, 1.0f}});
        break;
    case 'V':
        setWidth(0.74f);
        out.addPath({{0.0f, 0.0f}, {0.37f, 1.0f}, {0.74f, 0.0f}});
        break;
    case 'W':
        setWidth(1.08f);
        out.addPath({{0.0f, 0.0f}, {0.26f, 1.0f}, {0.54f, 0.12f}, {0.82f, 1.0f}, {1.08f, 0.0f}});
        break;
    case 'X':
        setWidth(0.70f);
        out.addPath({{0.0f, 0.0f}, {0.70f, 1.0f}});
        out.addPath({{0.70f, 0.0f}, {0.0f, 1.0f}});
        break;
    case 'Y':
        setWidth(0.72f);
        out.addPath({{0.0f, 0.0f}, {0.36f, 0.52f}, {0.72f, 0.0f}});
        out.addPath({{0.36f, 0.52f}, {0.36f, 1.0f}});
        break;
    case 'Z':
        setWidth(0.66f);
        out.addPath({{0.0f, 0.0f}, {0.66f, 0.0f}, {0.0f, 1.0f}, {0.66f, 1.0f}});
        break;
    case '1':
        setWidth(0.28f);
        out.addPath({{0.0f, 0.22f}, {0.28f, 0.0f}, {0.28f, 1.0f}});
        break;
    case '2':
        setWidth(0.58f);
        out.addArc({0.29f, 0.28f}, {0.28f, 0.28f}, -165.0f, 40.0f);
        out.addPath({{0.505f, 0.46f}, {0.0f, 1.0f}, {0.58f, 1.0f}});
        break;
    case '3':
        setWidth(0.56f);
        out.addArc({0.27f, 0.24f}, {0.25f, 0.24f}, -150.0f, 90.0f);
        out.addArc({0.27f, 0.74f}, {0.29f, 0.26f}, -90.0f, 150.0f);
        break;
    }
    return out;
}

// Letters after each other, or one of the signs that have a name. A small letter is a lower capital.
// With `only`, just that letter, where it is in the whole text.
Label makeLabel(const std::string& text, char only = '\0') {
    Label out;
    if (text == "+" || text == "-") {
        out.width = 0.8f;
        out.height = 0.8f;
        out.addPath({{0.0f, 0.4f}, {0.8f, 0.4f}});
        if (text == "+") {
            out.addPath({{0.4f, 0.0f}, {0.4f, 0.8f}});
        }
    } else if (text == "cross") {
        out.width = 0.84f;
        out.height = 0.84f;
        out.thickness = 0.13f;
        out.addPath({{0.0f, 0.0f}, {0.84f, 0.84f}});
        out.addPath({{0.84f, 0.0f}, {0.0f, 0.84f}});
    } else if (text == "circle") {
        out.width = 1.0f;
        out.thickness = 0.13f;
        out.addArc({0.5f, 0.5f}, {0.5f, 0.5f}, 0.0f, 360.0f);
    } else if (text == "square") {
        out.width = 0.84f;
        out.height = 0.84f;
        out.thickness = 0.13f;
        out.addPath({{0.0f, 0.0f}, {0.84f, 0.0f}, {0.84f, 0.84f}, {0.0f, 0.84f}, {0.0f, 0.0f}});
    } else if (text == "triangle") {
        out.width = 1.04f;
        out.height = 1.04f; // of which the lower part is empty, so that it looks centered
        out.thickness = 0.13f;
        out.addPath({{0.52f, 0.0f}, {1.04f, 0.88f}, {0.0f, 0.88f}, {0.52f, 0.0f}});
    } else if (text == "menu") {
        out.width = 0.9f;
        out.height = 0.7f;
        out.thickness = 0.12f;
        for (float y : {0.0f, 0.35f, 0.7f}) {
            out.addPath({{0.0f, y}, {0.9f, y}});
        }
    } else if (text == "view") {
        out.width = 0.95f;
        out.height = 0.8f;
        out.thickness = 0.1f;
        out.addPath({{0.3f, 0.3f}, {0.95f, 0.3f}, {0.95f, 0.8f}, {0.3f, 0.8f}, {0.3f, 0.3f}});
        out.addPath({{0.1f, 0.5f}, {0.0f, 0.5f}, {0.0f, 0.0f}, {0.65f, 0.0f}, {0.65f, 0.1f}});
    } else if (text == "create") {
        out.width = 0.9f;
        out.height = 0.7f;
        out.thickness = 0.13f;
        out.addPath({{0.0f, 0.12f}, {0.2f, 0.62f}});
        out.addPath({{0.45f, 0.0f}, {0.45f, 0.56f}});
        out.addPath({{0.9f, 0.12f}, {0.7f, 0.62f}});
    } else if (text == "enter") {
        out.width = 1.0f;
        out.height = 0.86f;
        out.thickness = 0.13f;
        out.addPath({{1.0f, 0.0f}, {1.0f, 0.56f}, {0.0f, 0.56f}});
        out.addPath({{0.3f, 0.26f}, {0.0f, 0.56f}, {0.3f, 0.86f}});
    } else if (text == "space") {
        out.width = 1.0f;
        out.height = 0.34f;
        out.thickness = 0.13f;
        out.addPath({{0.0f, 0.0f}, {0.0f, 0.34f}, {1.0f, 0.34f}, {1.0f, 0.0f}});
    } else {
        constexpr float GAP = 0.32f;
        for (char c : text) {
            const bool isSmall = c >= 'a' && c <= 'z';
            const float scale = isSmall ? 0.72f : 1.0f;
            const Label letter = makeLetter(isSmall ? static_cast<char>(c - ('a' - 'A')) : c);
            const float x = out.width == 0.0f ? 0.0f : out.width + GAP;
            for (const Line& line : letter.lines) {
                const auto place = [&](Point p) { return Point{x + p.x * scale, 1.0f - (1.0f - p.y) * scale}; };
                if (only == '\0' || only == c) {
                    out.lines.push_back({place(line.a), place(line.b)});
                }
            }
            out.width = x + letter.width * scale;
        }
    }
    return out;
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

class Canvas {
public:
    Canvas(uint32_t columns, uint32_t rows) {
        mPicture.width = columns * CELL_SIZE;
        mPicture.height = rows * CELL_SIZE;
        mPicture.rgba.assign(size_t{mPicture.width} * mPicture.height * 4, 0);
        for (size_t i = 3; i < mPicture.rgba.size(); i += 4) {
            mPicture.rgba[i] = 255;
        }
    }

    void setCell(uint32_t column, uint32_t row) {
        mColumn = column;
        mRow = row;
    }

    // Colors where `getDistance` of a point is negative.
    template <typename Function>
    void fill(Function getDistance, Color color) {
        forCell([&](Point p, uint8_t* pixel) {
            const float share = getShare(getDistance(p));
            const float values[] = {color.r, color.g, color.b};
            for (int i = 0; i < 3; i++) {
                pixel[i] = static_cast<uint8_t>(std::lround(pixel[i] + (values[i] - pixel[i]) * share));
            }
        });
    }
    void fill(const Box& box, Color color) {
        fill([&](Point p) { return box.getDistance(p); }, color);
    }
    void fillAll(Color color) {
        fill([](Point) { return -1.0f; }, color);
    }
    // Transparent outside.
    template <typename Function>
    void cutOut(Function getDistance) {
        forCell([&](Point p, uint8_t* pixel) {
            pixel[3] = static_cast<uint8_t>(std::lround(255.0f * getShare(getDistance(p))));
        });
    }

    // As large as fits into `size` around `center`, lines included. `border` makes the lines wider on both sides.
    void write(const Label& label, Point center, Point size, Color color, float border = 0.0f) {
        const float scale = std::min(size.x / (label.width + label.thickness),
                                     size.y / (label.height + label.thickness));
        std::vector<Line> lines;
        for (const Line& line : label.lines) {
            const auto place = [&](Point p) {
                return Point{center.x + (p.x - label.width / 2.0f) * scale,
                             center.y + (p.y - label.height / 2.0f) * scale};
            };
            lines.push_back({place(line.a), place(line.b)});
        }
        const float radius = label.thickness * scale / 2.0f + border;
        fill(
            [&](Point p) {
                if (std::abs(p.x - center.x) > size.x / 2.0f + 0.1f || std::abs(p.y - center.y) > size.y / 2.0f + 0.1f) {
                    return 1.0f;
                }
                float distance = 1.0f;
                for (const Line& line : lines) {
                    distance = std::min(distance, getDistanceToLine(p, line.a, line.b));
                }
                return distance - radius;
            },
            color);
    }

    Picture take() { return std::move(mPicture); }

private:
    static float getShare(float distance) { return std::clamp(0.5f - distance * CELL_SIZE, 0.0f, 1.0f); }

    template <typename Function>
    void forCell(Function function) {
        for (uint32_t y = 0; y < CELL_SIZE; y++) {
            uint8_t* pixel =
                &mPicture.rgba[(size_t{mRow * CELL_SIZE + y} * mPicture.width + mColumn * CELL_SIZE) * 4];
            for (uint32_t x = 0; x < CELL_SIZE; x++, pixel += 4) {
                function({(static_cast<float>(x) + 0.5f) / CELL_SIZE, (static_cast<float>(y) + 0.5f) / CELL_SIZE},
                         pixel);
            }
        }
    }

    Picture mPicture;
    uint32_t mColumn = 0, mRow = 0;
};

// ---------------------------------------------------------------------------
// Buttons
// ---------------------------------------------------------------------------

struct Button {
    const char* label;
    Color body = DARK;
    Color text = WHITE;
};

// By what is on a gamepad there, whatever is printed on it. ../gfx_aurora/input_aurora.hpp has the controls.
struct Buttons {
    Button south, east, west, north;
    Button leftShoulder, rightShoulder, leftTrigger, rightTrigger;
    Button start, back;
};

constexpr Buttons XBOX = {
    {"A", {54.0f, 145.0f, 58.0f}},  {"B", {200.0f, 48.0f, 44.0f}}, {"X", {40.0f, 104.0f, 200.0f}},
    {"Y", {222.0f, 164.0f, 30.0f}}, {"LB"}, {"RB"}, {"LT"}, {"RT"}, {"menu"}, {"view"},
};
constexpr Buttons PLAYSTATION = {
    {"cross", DARK, {140.0f, 178.0f, 240.0f}},  {"circle", DARK, {244.0f, 112.0f, 106.0f}},
    {"square", DARK, {236.0f, 150.0f, 200.0f}}, {"triangle", DARK, {84.0f, 206.0f, 170.0f}},
    {"L1"}, {"R1"}, {"L2"}, {"R2"}, {"menu"}, {"create"},
};
constexpr Buttons SWITCH = {
    {"B"}, {"A"}, {"Y"}, {"X"}, {"L"}, {"R"}, {"ZL"}, {"ZR"}, {"+"}, {"-"},
};

// The buttons of the Wii, for which the keyboard has keys of their own
enum WiiButton {
    CLASSIC_A, CLASSIC_B, CLASSIC_X, CLASSIC_Y, CLASSIC_L, CLASSIC_R, CLASSIC_ZL, CLASSIC_ZR,
    REMOTE_A, REMOTE_B, REMOTE_1, REMOTE_2, NUNCHUK_C, NUNCHUK_Z,
    PLUS, MINUS,
};
constexpr const char* KEYS[] = {
    "enter", "Esc", "C", "V", "Q", "E", "1", "3",
    "enter", "Esc", "C", "V", "Q", "E",
    "space", "-",
};

const Buttons& getButtons(Style style) {
    return style == Style::Xbox ? XBOX : style == Style::PlayStation ? PLAYSTATION : SWITCH;
}

Button getButton(Style style, WiiButton button) {
    if (style == Style::Keyboard) {
        return {KEYS[button], LIGHT, DARK};
    }
    const Buttons& buttons = getButtons(style);
    switch (button) {
    case CLASSIC_A:
    case REMOTE_B:
        return buttons.east;
    case CLASSIC_B:
    case REMOTE_A:
        return buttons.south;
    case CLASSIC_X:
    case REMOTE_2:
        return buttons.north;
    case CLASSIC_Y:
    case REMOTE_1:
        return buttons.west;
    case CLASSIC_L:
    case NUNCHUK_Z:
        return buttons.leftTrigger;
    case CLASSIC_R:
        return buttons.rightTrigger;
    case CLASSIC_ZL:
    case NUNCHUK_C:
        return buttons.leftShoulder;
    case CLASSIC_ZR:
        return buttons.rightShoulder;
    case PLUS:
        return buttons.start;
    case MINUS:
        return buttons.back;
    }
    return {};
}

const Box& getOutline(Style style, WiiButton button) {
    if (style == Style::Keyboard) {
        return KEY;
    }
    switch (button) {
    case CLASSIC_L:
    case CLASSIC_R:
    case NUNCHUK_Z:
        return TRIGGER;
    case CLASSIC_ZL:
    case CLASSIC_ZR:
    case NUNCHUK_C:
        return SHOULDER;
    default:
        return ROUND;
    }
}

// The smaller rectangle within an outline that a label may fill
Point getLabelSize(const Box& outline) {
    if (&outline == &ROUND) {
        return {0.5f, 0.46f};
    }
    if (&outline == &SHOULDER) {
        return {0.62f, 0.36f};
    }
    return {0.58f, 0.44f};
}

constexpr float RIM = 0.035f;

Picture renderPromptColor(Style style) {
    constexpr WiiButton CELLS[] = {
        CLASSIC_A, CLASSIC_B, CLASSIC_X, CLASSIC_Y, CLASSIC_L, CLASSIC_R, CLASSIC_ZL, CLASSIC_ZR,
        REMOTE_A,  REMOTE_B,  NUNCHUK_C, NUNCHUK_Z, REMOTE_1,  REMOTE_2,  PLUS,       MINUS,
    };
    Canvas canvas(4, 4);
    for (uint32_t i = 0; i < std::size(CELLS); i++) {
        const Button button = getButton(style, CELLS[i]);
        const Box& outline = getOutline(style, CELLS[i]);
        const Color rim = style == Style::Keyboard ? GRAY : LIGHT;
        canvas.setCell(i % 4, i / 4);
        canvas.fillAll(rim); // the mask cuts it out
        canvas.fill([&](Point p) { return outline.getDistance(p) + RIM; }, button.body);
        if (style == Style::Keyboard) {
            // The side of the key
            canvas.fill([&](Point p) { return std::max(outline.getDistance(p) + RIM, 0.83f - p.y); },
                        {178.0f, 182.0f, 192.0f});
        }
        canvas.write(makeLabel(button.label), {0.5f, style == Style::Keyboard ? 0.47f : 0.5f},
                     getLabelSize(outline), button.text);
    }
    return canvas.take();
}

Picture renderPromptMask(Style style) {
    // Which buttons of the other sheet use the cell. sIconUvs of src/atn/D2A_Manager.cpp has the pairs.
    constexpr struct {
        uint32_t column, row;
        WiiButton button;
    } CELLS[] = {
        {0, 0, CLASSIC_A}, {1, 0, REMOTE_B},  {2, 0, NUNCHUK_C}, {3, 0, NUNCHUK_Z},
        {0, 1, CLASSIC_L}, {2, 1, CLASSIC_ZL}, {3, 1, CLASSIC_R},
    };
    Canvas canvas(4, 4);
    for (const auto& cell : CELLS) {
        canvas.setCell(cell.column, cell.row);
        canvas.fill(getOutline(style, cell.button), WHITE);
    }
    // Behind the letter on a stick, which comes after it. Keys have no such letters. The letters have the colors of the
    // triggers, so they are cut out of the labels of those, together with some of the dark button around them.
    if (style != Style::Keyboard) {
        canvas.setCell(1, 1);
        canvas.fill(ROUND, WHITE);
        canvas.setCell(0, 2);
        canvas.write(makeLabel(getButton(style, CLASSIC_L).label, 'L'), {0.5f, 0.5f}, getLabelSize(TRIGGER), WHITE,
                     0.05f);
        canvas.setCell(1, 2);
        canvas.write(makeLabel(getButton(style, CLASSIC_R).label, 'R'), {0.5f, 0.5f}, getLabelSize(TRIGGER), WHITE,
                     0.05f);
    }
    return canvas.take();
}

Picture renderHudGlyphs(Style style) {
    constexpr struct {
        uint32_t column, row;
        WiiButton button;
    } CELLS[] = {
        {0, 0, REMOTE_A},  {1, 0, REMOTE_B},   {2, 0, MINUS},     {3, 0, NUNCHUK_Z},  {0, 1, NUNCHUK_C},
        {1, 1, CLASSIC_B}, {2, 1, PLUS},       {0, 2, CLASSIC_A}, {1, 2, CLASSIC_ZR}, {2, 2, CLASSIC_Y},
        {3, 2, CLASSIC_ZL}, {0, 3, CLASSIC_L}, {1, 3, CLASSIC_R}, {2, 3, CLASSIC_X},
    };
    Canvas canvas(4, 4);
    for (const auto& cell : CELLS) {
        canvas.setCell(cell.column, cell.row);
        canvas.write(makeLabel(getButton(style, cell.button).label), {0.5f, 0.5f}, {0.84f, 0.7f}, WHITE);
    }
    return canvas.take();
}

// ---------------------------------------------------------------------------
// The +Control Pad and the sticks
// ---------------------------------------------------------------------------

constexpr Point UP = {0.0f, -1.0f}, DOWN = {0.0f, 1.0f}, LEFT = {-1.0f, 0.0f}, RIGHT = {1.0f, 0.0f};

float getCrossDistance(Point p, float half, float arm) {
    const Box upright = {{0.5f, 0.5f}, {arm, half}, 0.05f, 0.05f};
    const Box level = {{0.5f, 0.5f}, {half, arm}, 0.05f, 0.05f};
    return std::min(upright.getDistance(p), level.getDistance(p));
}

// The keys of the four directions, as they are on a keyboard
constexpr struct {
    Point direction;
    Box box;
    const char* letter;
} DIRECTION_KEYS[] = {
    {UP, {{0.5f, 0.315f}, {0.145f, 0.145f}, 0.045f, 0.045f}, "W"},
    {LEFT, {{0.185f, 0.625f}, {0.145f, 0.145f}, 0.045f, 0.045f}, "A"},
    {DOWN, {{0.5f, 0.625f}, {0.145f, 0.145f}, 0.045f, 0.045f}, "S"},
    {RIGHT, {{0.815f, 0.625f}, {0.145f, 0.145f}, 0.045f, 0.045f}, "D"},
};

float getKeysDistance(Point p) {
    float distance = 1.0f;
    for (const auto& key : DIRECTION_KEYS) {
        distance = std::min(distance, key.box.getDistance(p));
    }
    return distance;
}

float getDpadDistance(Point p, Style style) {
    return style == Style::Keyboard ? getKeysDistance(p) : getCrossDistance(p, 0.43f, 0.16f);
}

Label makeArrow(Point direction) {
    Label out;
    out.width = 0.8f;
    out.height = 0.8f;
    out.thickness = 0.16f;
    const auto turn = [&](float along, float across) {
        return Point{0.4f + direction.x * along - direction.y * across, 0.4f + direction.y * along + direction.x * across};
    };
    out.addPath({turn(-0.4f, 0.0f), turn(0.4f, 0.0f)});
    out.addPath({turn(0.05f, -0.35f), turn(0.4f, 0.0f), turn(0.05f, 0.35f)});
    return out;
}

void drawDpad(Canvas& canvas, Style style) {
    canvas.fillAll(style == Style::Keyboard ? GRAY : LIGHT);
    canvas.fill([&](Point p) { return getDpadDistance(p, style) + (style == Style::Keyboard ? 0.02f : RIM); },
                style == Style::Keyboard ? LIGHT : DARK);
    for (const auto& key : DIRECTION_KEYS) {
        if (style == Style::Keyboard) {
            canvas.write(makeArrow(key.direction), key.box.center, {0.17f, 0.17f}, DARK);
        } else {
            canvas.write(makeArrow(key.direction),
                         {0.5f + key.direction.x * 0.27f, 0.5f + key.direction.y * 0.27f}, {0.16f, 0.16f}, LIGHT);
        }
    }
}

// White keys with holes for the letters: the game takes the brightness for the opacity.
void drawStickKeys(Canvas& canvas, bool withUp, bool withOthers, float scale = 1.0f, float moveUp = 0.0f) {
    for (const auto& key : DIRECTION_KEYS) {
        if (key.direction.y < 0.0f ? withUp : withOthers) {
            Box box = key.box;
            box.center = {0.5f + (box.center.x - 0.5f) * scale, box.center.y * scale - moveUp};
            box.half = {box.half.x * scale, box.half.y * scale};
            canvas.fill(box, WHITE);
            canvas.write(makeLabel(key.letter), box.center, {0.18f * scale, 0.16f * scale}, DARK);
        }
    }
}

} // namespace

const char* getTextureName(Sheet sheet) {
    switch (sheet) {
    case Sheet::PromptColor:
        return "tex1_256x256_8797276bca6f38d0_14.png";
    case Sheet::PromptMask:
        return "tex1_256x256_3df9c2083a08b6d4_14.png";
    case Sheet::HudGlyphs:
        return "tex1_128x128_d00268462c0c911d_14.png";
    case Sheet::DpadColor:
        return "tex1_64x64_cacefc8553b39f8b_14.png";
    case Sheet::DpadMask:
        return "tex1_64x64_ef629c04ff386d8d_14.png";
    case Sheet::HudDpad:
        return "tex1_32x32_6f40d1d9612b4abc_14.png";
    case Sheet::CloseButton:
        return "tex1_64x64_dcb1ee81007c92c6_14.png";
    case Sheet::Stick:
        return "tex1_128x64_14fc4bc94bd46f53_14.png";
    case Sheet::StickUp:
        return "tex1_64x64_e94ca35048706750_14.png";
    case Sheet::StickOthers:
        return "tex1_64x64_c0fdcac9c2201686_14.png";
    case Sheet::StickGlow:
        return "tex1_64x64_7782b750bf8539a5_6.png";
    }
    return "";
}

bool isReplaced(Sheet sheet, Style style) { return sheet < Sheet::Stick || style == Style::Keyboard; }

Picture render(Sheet sheet, Style style) {
    if (!isReplaced(sheet, style)) {
        return {};
    }
    switch (sheet) {
    case Sheet::PromptColor:
        return renderPromptColor(style);
    case Sheet::PromptMask:
        return renderPromptMask(style);
    case Sheet::HudGlyphs:
        return renderHudGlyphs(style);
    default:
        break;
    }

    Canvas canvas(sheet == Sheet::Stick ? 2 : 1, 1);
    switch (sheet) {
    case Sheet::DpadColor:
        drawDpad(canvas, style);
        break;
    case Sheet::DpadMask:
        canvas.fill([&](Point p) { return getDpadDistance(p, style); }, WHITE);
        break;
    case Sheet::HudDpad:
        drawDpad(canvas, style);
        canvas.cutOut([&](Point p) { return getDpadDistance(p, style); });
        break;
    case Sheet::CloseButton: {
        const Box& outline = style == Style::Keyboard ? KEY : ROUND;
        canvas.fill(outline, WHITE);
        canvas.fill([&](Point p) { return outline.getDistance(p) + 0.04f; }, BLACK);
        canvas.write(makeLabel(getButton(style, PLUS).label), {0.5f, 0.5f}, {0.46f, 0.42f}, WHITE);
        break;
    }
    case Sheet::Stick:
        canvas.setCell(1, 0); // the keys throw no shadow
        drawStickKeys(canvas, true, true, 0.9f, 0.145f); // the game shows little more than the upper half
        break;
    case Sheet::StickUp:
        drawStickKeys(canvas, true, false);
        break;
    case Sheet::StickOthers:
        drawStickKeys(canvas, false, true);
        break;
    default: // StickGlow: nothing
        canvas.cutOut([](Point) { return 1.0f; });
        break;
    }
    return canvas.take();
}

} // namespace button_glyphs
} // namespace tns
