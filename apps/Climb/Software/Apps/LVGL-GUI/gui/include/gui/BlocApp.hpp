// The whole GUI: one LVGL screen, redrawn when the state changes.
#ifndef BLOC_APP_HPP
#define BLOC_APP_HPP

#include "lvgl.h"

#include "SDK/Interfaces/ICustomMessageHandler.hpp"
#include "SDK/Kernel/Kernel.hpp"

#include "Commands.hpp"

class BlocApp : public SDK::Interface::ICustomMessageHandler
{
public:
    BlocApp();

private:
    bool customMessageHandler(SDK::MessageBase* msg) override;
    static void keyCb(lv_event_t* e);
    void onKey(uint8_t key);
    void send(CustomMessage::Action action);
    void exit();

    void render();
    void drawSetup();
    void drawPick();
    void drawClimb();
    void drawResult();
    void drawHrPill(int y);
    void drawRest();
    void drawPyramid();
    void drawEffort();
    void drawHistory();
    uint8_t pages() const;
    void turnPage(int step);
    void drawMenu();

    const SDK::Kernel&  mKernel;
    lv_obj_t*           mRoot     = nullptr;
    CustomMessage::View mView{};
    bool                mMenu     = false;
    uint8_t             mMenuRow  = 0;
    uint8_t             mSetupRow = 0;
    uint8_t             mPage     = 0;      // summary: pyramid, effort, history...
};

#endif  // BLOC_APP_HPP
