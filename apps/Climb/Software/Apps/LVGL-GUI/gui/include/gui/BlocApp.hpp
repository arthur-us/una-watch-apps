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
    // Full-screen moments, plus the pyramid building up (BUILD).
    enum class Anim : uint8_t { NONE, SENT, FAIL, GO, BUILD };

    void play(Anim anim);
    void stop();
    static void frameCb(lv_timer_t* t);
    static void triangleCb(lv_event_t* e);
    void triangle(int x0, int y0, int x1, int y1, int x2, int y2, uint32_t color);
    void chip(int cx, int cy, const char* s, uint32_t fill, uint32_t ink);
    void stripe(int x, int y, uint32_t color);
    void stroke(int x0, int y0, int x1, int y1, int width, uint32_t color);
    void climber(int x, int y, int pose, uint32_t color);
    void drawSent();
    void drawFail();
    void drawGo();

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

    Anim                mAnim     = Anim::NONE;
    uint8_t             mFrame    = 0;
    lv_timer_t*         mTimer    = nullptr;

    // Storage for what LVGL draws by reference, reset at every render.
    struct Triangle { int16_t x[3], y[3]; uint32_t color; };
    static constexpr uint8_t kTriangles = 16, kStrokes = 12;
    Triangle            mTri[kTriangles]{};
    lv_point_precise_t  mPts[kStrokes][2]{};
    uint8_t             mTriCount = 0, mStrokeCount = 0;
};

#endif  // BLOC_APP_HPP
