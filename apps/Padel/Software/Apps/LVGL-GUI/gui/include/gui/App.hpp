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
    enum class Overlay : uint8_t { NONE, GOLDEN, SIDES, GAME, MENU, SERVE };

    bool customMessageHandler(SDK::MessageBase* msg) override;
    static void keyCb(lv_event_t* e);
    static void frameCb(lv_timer_t* t);
    static void triangleCb(lv_event_t* e);
    void onKey(uint8_t key);
    void send(CustomMessage::Action action);
    void closeOverlay();
    void exit();

    void render();
    void drawSetup();
    void drawCourt();
    void drawServe();
    void openServe();
    void drawGolden();
    void drawSides();
    void drawGame();
    void triangle(int x0, int y0, int x1, int y1, int x2, int y2, uint32_t color);
    void chip(int cx, int cy, const char* s, uint32_t fill, uint32_t ink);
    void stripes(uint32_t color);
    void swirl(int from, uint32_t color);
    int  bounce(int rest) const;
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
    int8_t              mServeChoice = -1;  // "who serves?": team picked, -1 while waiting
    uint8_t             mFrame   = 0;      // animation step of the alert

    // Triangles of the current screen, drawn by LVGL draw events (no canvas).
    struct Triangle { int16_t x[3], y[3]; uint32_t color; };
    static constexpr uint8_t kTriangles = 32;
    Triangle            mTri[kTriangles]{};
    uint8_t             mTriCount = 0;
};

#endif  // PADEL_APP_HPP
