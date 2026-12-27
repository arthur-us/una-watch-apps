// The whole GUI: one LVGL screen, redrawn when the state changes.
#ifndef PADEL_APP_HPP
#define PADEL_APP_HPP

#include "lvgl.h"

#include "SDK/Interfaces/ICustomMessageHandler.hpp"
#include "SDK/Kernel/Kernel.hpp"

#include "Commands.hpp"

class PadelApp : public SDK::Interface::ICustomMessageHandler
{
public:
    PadelApp();

private:
    enum class Overlay : uint8_t { NONE, GOLDEN, SIDES, MENU };

    bool customMessageHandler(SDK::MessageBase* msg) override;
    static void keyCb(lv_event_t* e);
    static void alertDoneCb(lv_timer_t* t);
    void onKey(uint8_t key);
    void send(CustomMessage::Action action);
    void closeOverlay();
    void exit();

    void render();
    void drawSetup();
    void drawCourt();
    void drawGolden();
    void drawSides();
    void drawMenu();
    void drawSummary();
    void drawPointStats();
    void drawEffort();

    const SDK::Kernel&  mKernel;
    lv_obj_t*           mRoot    = nullptr;
    lv_timer_t*         mTimer   = nullptr;
    CustomMessage::View mView{};
    Overlay             mOverlay = Overlay::NONE;
    uint8_t             mSeenSeq = 0;
    uint8_t             mSetupRow = 0;
    uint8_t             mPage     = 0;      // summary: score, points, effort
    uint8_t             mMenuRow = 0;
};

#endif  // PADEL_APP_HPP
