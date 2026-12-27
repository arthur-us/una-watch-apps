// Messages between the service (source of truth) and the GUI.
#ifndef COMMANDS_HPP
#define COMMANDS_HPP

#include <cstdint>

#include "SDK/Messages/MessageBase.hpp"
#include "Session.hpp"

#pragma pack(push, 4)
namespace CustomMessage {

constexpr SDK::MessageType::Type STATE  = 0x00000001;  // service -> GUI
constexpr SDK::MessageType::Type ACTION = 0x00000002;  // GUI -> service

enum class Action : uint8_t {
    TOGGLE_SCALE, CYCLE_REST, START, HARDER, EASIER, CLIMB, SENT, FAIL,
    NEXT, RETRY, CANCEL, STOP, KEEP_CLIMBING, UNDO, FINISH, RESUME_SESSION, HISTORY, SAVE, DISCARD
};
constexpr uint8_t kRows = 5;             // history lines per page

enum class Phase : uint8_t { SETUP, PICK, CLIMB, RESULT, REST, SUMMARY };

struct View {
    Phase       phase       = Phase::SETUP;
    Bloc::Scale scale       = Bloc::Scale::FONT;
    uint8_t     grade       = 4;
    uint8_t     boulder     = 1;
    uint16_t    restTotal   = 0;     // seconds, 0 = free rest (counts up)
    uint16_t    restLeft    = 0;
    uint16_t    restElapsed = 0;
    uint16_t    climbSec    = 0;     // time on the current attempt
    uint8_t     lastSent    = 0;
    uint8_t     hr          = 0;     // 0 = no reading
    uint8_t     hrZone      = 0;     // 0 = below zone 1, then 1..5
    uint8_t     hrAvg       = 0;
    uint32_t    durationSec = 0;
    Bloc::Tally tally{};
    uint8_t     hrMax       = 0;
    uint16_t    kcal        = 0;     // estimate
    uint32_t    climbTotal  = 0;     // seconds on the wall
    uint8_t     logged      = 0;     // attempts in the history
    uint8_t     firstRow    = 0;     // index of rows[0]
    Bloc::Attempt rows[kRows]{};
};

struct StateMsg : public SDK::MessageBase {
    View view{};
    StateMsg() : SDK::MessageBase(STATE) {}
    explicit StateMsg(const View& v) : StateMsg() { view = v; }
};

struct ActionMsg : public SDK::MessageBase {
    Action action = Action::CANCEL;
    uint8_t arg   = 0;               // HISTORY: first attempt wanted
    ActionMsg() : SDK::MessageBase(ACTION) {}
    explicit ActionMsg(Action a, uint8_t n = 0) : ActionMsg()
    {
        action = a;
        arg    = n;
    }
};

static_assert(sizeof(StateMsg) <= 256, "watch drops messages over 256 bytes");

}  // namespace CustomMessage
#pragma pack(pop)

#endif  // COMMANDS_HPP
