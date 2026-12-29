// joystick_reader_test.cpp - the reading of joysticks, over a few made-up ones in the place of SDL's.
#include "test.h"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <vector>
#include "joysticks/joystick_reader.h"

namespace {

using dtvr::ControllerButton;
using dtvr::JoystickReader;
using dtvr::JoystickUse;

struct FakeStick {
    SDL_JoystickID id = 0;
    std::uint16_t product = 0;
    bool gamepad = false;
    int uses = 0;  // times it is open
    std::vector<int> down{};
    std::uint8_t hat = 0;
};

constexpr std::uint16_t kVendor = 0x231D;
constexpr std::uint16_t kRightProduct = 0x0200;
constexpr std::uint16_t kLeftProduct = 0x0201;
constexpr int kStickButtons = 128;
constexpr Uint64 kLongAfter = SDL_NS_PER_SECOND;

struct FakeSdl {
    std::vector<FakeStick> sticks;
    Uint64 now = 0;
    int calls = 0;  // of any function
};

FakeSdl &fake() {
    static FakeSdl instance;
    return instance;
}

FakeStick *stickOf(SDL_JoystickID which) {
    fake().calls++;
    for (FakeStick &stick : fake().sticks) {
        if (stick.id == which) {
            return &stick;
        }
    }
    return nullptr;
}

FakeStick *stickOf(SDL_Joystick *opened) {
    fake().calls++;
    return reinterpret_cast<FakeStick *>(opened);
}

SDL_JoystickID *SDLCALL listed(int *count) {
    fake().calls++;
    // NOLINTNEXTLINE(cppcoreguidelines-no-malloc): freed as SDL's own lists are, by free()
    auto *const ids = static_cast<SDL_JoystickID *>(std::calloc(fake().sticks.size() + 1, sizeof(SDL_JoystickID)));
    *count = 0;
    for (const FakeStick &stick : fake().sticks) {
        ids[(*count)++] = stick.id;
    }
    return ids;
}

SDL_Joystick *SDLCALL opened(SDL_JoystickID which) {
    FakeStick *const stick = stickOf(which);
    stick->uses++;
    return reinterpret_cast<SDL_Joystick *>(stick);
}

constexpr dtvr::JoystickCalls kFakeCalls{
    .SDL_GetJoysticks = &listed,
    .SDL_free = [](void *memory) { std::free(memory); },
    .SDL_IsGamepad = [](SDL_JoystickID which) { return stickOf(which)->gamepad; },
    .SDL_GetJoystickVendorForID = [](SDL_JoystickID) -> Uint16 { return kVendor; },
    .SDL_GetJoystickProductForID = [](SDL_JoystickID which) -> Uint16 { return stickOf(which)->product; },
    .SDL_GetJoystickNameForID = [](SDL_JoystickID) { return "Stick"; },
    .SDL_OpenJoystick = &opened,
    .SDL_CloseJoystick = [](SDL_Joystick *one) { stickOf(one)->uses--; },
    .SDL_GetNumJoystickButtons = [](SDL_Joystick *) { return kStickButtons; },
    .SDL_GetNumJoystickHats = [](SDL_Joystick *) { return 1; },
    .SDL_GetJoystickButton = [](SDL_Joystick *one,
                                int button) { return std::ranges::count(stickOf(one)->down, button) != 0; },
    .SDL_GetJoystickHat = [](SDL_Joystick *one, int) -> Uint8 { return stickOf(one)->hat; },
    .SDL_GetTicksNS = [] { return fake().now; }};

constexpr ControllerButton rightButton(int number) {
    return {.number = number, .joystick = dtvr::JoystickModel{.vendor = kVendor, .product = kRightProduct}};
}

// A right stick, a left one, and a gamepad, which SDL lists among the joysticks too.
void connect() {
    fake() = {};
    fake().sticks.push_back({.id = 1, .product = kRightProduct});
    fake().sticks.push_back({.id = 2, .product = kLeftProduct});
    fake().sticks.push_back({.id = 3, .product = kRightProduct, .gamepad = true});
}

FakeStick &rightStick() {
    return fake().sticks[0];
}

bool isDown(const JoystickReader &reader, const ControllerButton &button) {
    return dtvr::ControllersDown{.joysticks = reader.down()}.has(button);
}

}  // namespace

TEST(joysticks_cost_no_call_without_a_bound_button) {
    connect();
    JoystickReader reader;
    reader.start(kFakeCalls);
    for (int frame = 0; frame < 3; frame++) {
        CHECK(!reader.read(JoystickUse::play));
    }
    CHECK(fake().calls == 0 && reader.down().empty());
}

TEST(joysticks_only_the_bound_model_is_open_and_only_its_button_read) {
    connect();
    JoystickReader reader;
    reader.start(kFakeCalls);
    reader.bind({{.button = rightButton(4)}});
    CHECK(reader.read(JoystickUse::play) && reader.openCount() == 1);
    CHECK(fake().sticks[0].uses == 1 && fake().sticks[1].uses == 0 && fake().sticks[2].uses == 0);
    CHECK(reader.names().size() == 2);  // without the gamepad
    fake().now += kLongAfter;
    CHECK(!reader.read(JoystickUse::play));
    fake().calls = 0;
    constexpr int kUnbound = 7;
    rightStick().down = {4, kUnbound};
    CHECK(!reader.read(JoystickUse::play));
    CHECK(fake().calls == 1 && reader.down().size() == 1 && isDown(reader, rightButton(4)));
    CHECK(reader.modelOf(SDL_JoystickID{1}) == rightButton(4).joystick && !reader.modelOf(SDL_JoystickID{2}));
    reader.bind({});
    CHECK(!reader.read(JoystickUse::play) && rightStick().uses == 0 && reader.down().empty());
}

TEST(joysticks_that_come_and_go_are_followed) {
    connect();
    const std::vector<FakeStick> all = fake().sticks;
    fake().sticks.erase(fake().sticks.begin());
    JoystickReader reader;
    reader.start(kFakeCalls);
    reader.bind({{.button = rightButton(4)}});
    CHECK(reader.read(JoystickUse::play) && reader.openCount() == 0 && reader.down().empty());  // not there: nothing
    fake().sticks = all;
    CHECK(!reader.read(JoystickUse::play) && reader.openCount() == 0);  // SDL has not said so yet
    reader.devicesChanged();
    CHECK(reader.read(JoystickUse::play) && reader.openCount() == 1);
    reader.stop();
    CHECK(rightStick().uses == 0);
}

TEST(joysticks_a_switch_on_before_counts_once_let_go_but_as_a_held_one_at_once) {
    constexpr int kHeld = 5;
    connect();
    rightStick().down = {4, kHeld};
    JoystickReader reader;
    reader.start(kFakeCalls);
    reader.bind({{.button = rightButton(4)}, {.button = rightButton(kHeld), .held = true}});
    reader.read(JoystickUse::play);
    CHECK(!isDown(reader, rightButton(4)) && isDown(reader, rightButton(kHeld)));
    fake().now += kLongAfter;
    reader.read(JoystickUse::play);
    CHECK(!isDown(reader, rightButton(4)) && isDown(reader, rightButton(kHeld)));
    rightStick().down = {};
    reader.read(JoystickUse::play);
    rightStick().down = {4};
    reader.read(JoystickUse::play);
    CHECK(isDown(reader, rightButton(4)));
    reader.stop();
}

TEST(joysticks_all_are_read_while_the_player_chooses) {
    connect();
    JoystickReader reader;
    reader.start(kFakeCalls);
    CHECK(reader.read(JoystickUse::shown) && reader.openCount() == 0 && reader.names().size() == 2);
    CHECK(reader.read(JoystickUse::choosing) && reader.openCount() == 2);
    constexpr int kSwitch = 9;
    rightStick().down = {kSwitch};  // SDL tells of a switch that is on a moment after it opened the joystick
    reader.read(JoystickUse::choosing);
    fake().now += kLongAfter;
    reader.read(JoystickUse::choosing);
    CHECK(reader.down().empty());
    constexpr int kLastButton = kStickButtons - 1;
    rightStick().down = {kSwitch, kLastButton};
    rightStick().hat = SDL_HAT_LEFT;
    reader.read(JoystickUse::choosing);
    constexpr int kLeftWay = 3;
    CHECK(reader.down().size() == 2 && isDown(reader, rightButton(kLastButton)) &&
          isDown(reader, rightButton(dtvr::joystick::hatNumber(0, kLeftWay))));
    CHECK(reader.read(JoystickUse::shown) && reader.openCount() == 0 && rightStick().uses == 0);
}
