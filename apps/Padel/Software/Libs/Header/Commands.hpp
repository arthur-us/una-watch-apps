// Messages between the service (source of truth) and the GUI.
#ifndef COMMANDS_HPP
#define COMMANDS_HPP

#include <cstdint>

#include "SDK/Messages/MessageBase.hpp"
#include "PadelScore.hpp"

#pragma pack(push, 4)
namespace CustomMessage {

constexpr SDK::MessageType::Type STATE  = 0x00000001;  // service -> GUI
constexpr SDK::MessageType::Type ACTION = 0x00000002;  // GUI -> service

enum class Action : uint8_t { START, POINT_US, POINT_THEM, UNDO, SAVE, DISCARD, SETTINGS, FINISH, RESUME_MATCH };
enum class Court : uint8_t { BLUE, BLACK, WHITE };
enum class Phase : uint8_t { SETUP, PLAYING, FINISHED };

constexpr uint8_t kHrBars = 12;

struct View {
    Phase          phase       = Phase::SETUP;
    Padel::State   score{};
    uint8_t        goldenRule  = 1;
    Court          court       = Court::BLUE;
    uint8_t        firstServer = 0;
    uint8_t        hrZone      = 0;     // 0 = below zone 1, then 1..5
    uint8_t        eventSeq    = 0;     // changes when a new alert must show
    uint8_t        hr          = 0;     // current heart rate, 0 = no reading
    uint8_t        hrAvg       = 0;
    uint8_t        hrBars[kHrBars] = {};
    uint32_t       durationSec = 0;
    uint8_t        hrMax       = 0;
    uint16_t       kcal        = 0;     // estimate
    uint32_t       steps       = 0;
};

struct StateMsg : public SDK::MessageBase {
    View view{};
    StateMsg() : SDK::MessageBase(STATE) {}
    explicit StateMsg(const View& v) : StateMsg() { view = v; }
};

struct ActionMsg : public SDK::MessageBase {
    Action  action     = Action::UNDO;
    uint8_t golden     = 1;
    uint8_t firstServer = 0;
    Court   court      = Court::BLUE;
    ActionMsg() : SDK::MessageBase(ACTION) {}
    explicit ActionMsg(Action a, uint8_t g = 1, uint8_t s = 0, Court c = Court::BLUE) : ActionMsg()
    {
        action      = a;
        golden      = g;
        firstServer = s;
        court       = c;
    }
};

static_assert(sizeof(StateMsg) <= 256, "watch drops messages over 256 bytes");
static_assert(sizeof(ActionMsg) <= 256, "watch drops messages over 256 bytes");

}  // namespace CustomMessage
#pragma pack(pop)

#endif  // COMMANDS_HPP
