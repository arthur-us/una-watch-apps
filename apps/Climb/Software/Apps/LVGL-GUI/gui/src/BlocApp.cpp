#include "gui/BlocApp.hpp"

#include <cstdio>

#include "SDK/GUI/Button.hpp"
#include "SDK/Kernel/KernelProviderGUI.hpp"
#include "SDK/Messages/MessageGuard.hpp"
#include "SDK/Port/LVGL/LvglPort.hpp"

LV_FONT_DECLARE(poppins_14)
LV_FONT_DECLARE(poppins_20)
LV_FONT_DECLARE(poppins_30)
LV_FONT_DECLARE(poppins_50)
// Montserrat Black Italic (SIL OFL).
LV_FONT_DECLARE(mont_title)
LV_FONT_DECLARE(mont_big)
LV_FONT_DECLARE(mont_head)
LV_FONT_DECLARE(mont_tag)

using CustomMessage::Action;
using CustomMessage::Phase;
namespace Btn = SDK::GUI::Button;

namespace {
// Only the panel's 64 colours: every channel is 00, 55, AA or FF.
constexpr uint32_t WHITE = 0xFFFFFF, BLACK = 0x000000, YELLOW = 0xFFFF00, RED = 0xFF0000,
                   ORANGE = 0xFF5500, GREEN = 0x00AA00, CYAN = 0x00FFFF, GREY = 0xAAAAAA,
                   DARK = 0x555555, BLUE = 0x0055FF;

lv_obj_t* box(lv_obj_t* parent, int x, int y, int w, int h, uint32_t color, int radius = 0)
{
    lv_obj_t* o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_radius(o, radius, 0);
    lv_obj_set_style_bg_color(o, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    return o;
}

void dot(lv_obj_t* p, int cx, int cy, int r, uint32_t color)
{
    box(p, cx - r, cy - r, 2 * r, 2 * r, color, LV_RADIUS_CIRCLE);
}

// Text centred on (cx, cy).
void text(lv_obj_t* parent, int cx, int cy, const char* s, const lv_font_t* font, uint32_t color)
{
    lv_obj_t* l = lv_label_create(parent);
    lv_label_set_text(l, s);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    lv_obj_align(l, LV_ALIGN_CENTER, cx - 120, cy - 120);
}

// Coloured mark on the rim, next to a physical button. Angle: 0 = 3 o'clock, clockwise.
void hint(lv_obj_t* parent, int angle, uint32_t color)
{
    lv_obj_t* a = lv_arc_create(parent);
    lv_obj_remove_style_all(a);
    lv_obj_set_size(a, 236, 236);
    lv_obj_center(a);
    lv_arc_set_bg_angles(a, angle - 9, angle + 9);
    lv_obj_set_style_arc_width(a, 7, LV_PART_MAIN);
    lv_obj_set_style_arc_color(a, lv_color_hex(color), LV_PART_MAIN);
    lv_obj_set_style_arc_opa(a, LV_OPA_COVER, LV_PART_MAIN);
}
constexpr int R1_AT = 330, R2_AT = 30, L2_AT = 150, L1_AT = 210;

void arc(lv_obj_t* parent, int size, int width, int from, int to, uint32_t color)
{
    lv_obj_t* a = lv_arc_create(parent);
    lv_obj_remove_style_all(a);
    lv_obj_set_size(a, size, size);
    lv_obj_center(a);
    lv_arc_set_bg_angles(a, from, to);
    lv_obj_set_style_arc_width(a, width, LV_PART_MAIN);
    lv_obj_set_style_arc_color(a, lv_color_hex(color), LV_PART_MAIN);
    lv_obj_set_style_arc_opa(a, LV_OPA_COVER, LV_PART_MAIN);
}

// One colour per difficulty band, easiest to hardest.
constexpr uint32_t kBand[] = {GREEN, CYAN, BLUE, YELLOW, ORANGE, RED, WHITE};
constexpr int      kBandOf[Bloc::kGrades] = {0, 0, 0, 1, 2, 3, 3, 4, 4, 4, 5, 5, 5, 6, 6, 6};

void mmss(char* out, size_t size, unsigned seconds)
{
    snprintf(out, size, "%u:%02u", seconds / 60, seconds % 60);
}

// A running time in fixed cells, so that the italic digits do not dance.
void clockText(lv_obj_t* parent, int cx, int cy, const char* s, uint32_t color)
{
    constexpr int kDigit = 42, kColon = 20;
    int width = 0;
    for (const char* c = s; *c; ++c) {
        width += *c == ':' ? kColon : kDigit;
    }
    int x = cx - width / 2;
    for (const char* c = s; *c; ++c) {
        const int  w     = *c == ':' ? kColon : kDigit;
        const char one[] = {*c, 0};
        text(parent, x + w / 2, cy, one, &mont_big, color);
        x += w;
    }
}
constexpr uint32_t FRAME_MS = 80;
}  // namespace

BlocApp::BlocApp()
    : mKernel(SDK::KernelProviderGUI::GetInstance().getKernel())
{
    SDK::LVGL::Port::GetInstance().setCustomMessageHandler(this);
    mRoot = lv_obj_create(nullptr);
    lv_obj_remove_style_all(mRoot);
    lv_obj_set_style_bg_opa(mRoot, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(mRoot, &BlocApp::keyCb, LV_EVENT_KEY, this);
    lv_screen_load(mRoot);
    render();
}

bool BlocApp::customMessageHandler(SDK::MessageBase* msg)
{
    if (msg->getType() != CustomMessage::STATE) {
        return false;
    }
    const CustomMessage::View next = static_cast<CustomMessage::StateMsg*>(msg)->view;
    const bool go = next.phase == Phase::REST && mView.phase == Phase::REST &&
                    next.restTotal && mView.restLeft && !next.restLeft;
    mView = next;
    if (go) {
        play(Anim::GO);
    } else if ((mAnim == Anim::SENT || mAnim == Anim::FAIL || mAnim == Anim::GO) &&
               mView.phase != Phase::REST) {
        stop();
    }
    render();
    return true;
}

void BlocApp::keyCb(lv_event_t* e)
{
    static_cast<BlocApp*>(lv_event_get_user_data(e))->onKey(static_cast<uint8_t>(lv_event_get_key(e)));
}

void BlocApp::send(Action action)
{
    if (action == Action::FINISH) {
        mPage = 0;
    }
    SDK::send_msg<CustomMessage::ActionMsg>(mKernel, action);

    // Move to the next screen at once: a quick second press must not be read
    // against the old one while the service's answer is still on its way.
    switch (action) {
        case Action::START:
        case Action::NEXT:
        case Action::CANCEL:
        case Action::RESUME_SESSION: mView.phase = Phase::PICK;    break;
        case Action::CLIMB:
        case Action::RETRY:          mView.climbSec = 0;           mView.phase = Phase::CLIMB; break;
        case Action::KEEP_CLIMBING:  mView.phase = Phase::CLIMB;   break;
        case Action::STOP:
        case Action::UNDO:           mView.phase = Phase::RESULT;  break;
        case Action::FINISH:         mView.phase = Phase::SUMMARY; break;
        case Action::SENT:
        case Action::FAIL:
            mView.phase    = Phase::REST;
            mView.lastSent = action == Action::SENT ? 1 : 0;
            mView.restLeft    = mView.restTotal;
            mView.restElapsed = 0;
            break;
        default:                     break;
    }
    if (action == Action::SENT)   { play(Anim::SENT); }
    if (action == Action::FAIL)   { play(Anim::FAIL); }
    if (action == Action::FINISH) { play(Anim::BUILD); }
}

void BlocApp::play(Anim anim)
{
    stop();
    mAnim  = anim;
    mFrame = 0;
    mTimer = lv_timer_create(&BlocApp::frameCb, FRAME_MS, this);
}

void BlocApp::stop()
{
    if (mTimer) {
        lv_timer_delete(mTimer);
        mTimer = nullptr;
    }
    mAnim = Anim::NONE;
}

void BlocApp::frameCb(lv_timer_t* t)
{
    auto* self = static_cast<BlocApp*>(lv_timer_get_user_data(t));
    const uint8_t last = self->mAnim == Anim::BUILD ? 14 : self->mAnim == Anim::SENT ? 30 : 24;
    if (++self->mFrame >= last) {
        self->stop();
    }
    self->render();
}

void BlocApp::exit()
{
    SDK::LVGL::Port::GetInstance().setCustomMessageHandler(nullptr);
    mKernel.sys.exit();
}

void BlocApp::onKey(uint8_t key)
{
    if (key != Btn::L1 && key != Btn::L2 && key != Btn::R1 && key != Btn::R2) {
        return;
    }
    if (mAnim != Anim::NONE) {                 // a press skips the animation, nothing else
        const bool overlay = mAnim != Anim::BUILD;
        stop();
        if (overlay) {
            render();
            return;
        }
    }
    if (mMenu) {                               // Resume / Finish / Discard
        if (key == Btn::L1) { mMenuRow = static_cast<uint8_t>((mMenuRow + 2) % 3); }
        if (key == Btn::L2) { mMenuRow = static_cast<uint8_t>((mMenuRow + 1) % 3); }
        if (key == Btn::R2) { mMenu = false; }
        if (key == Btn::R1) {
            mMenu = false;
            if (mMenuRow == 1) { send(Action::FINISH); }
            if (mMenuRow == 2) { send(Action::DISCARD); exit(); return; }
        }
        render();
        return;
    }
    switch (mView.phase) {
        case Phase::SETUP:
            if (key == Btn::L1) { mSetupRow = static_cast<uint8_t>((mSetupRow + 2) % 3); }
            if (key == Btn::L2) { mSetupRow = static_cast<uint8_t>((mSetupRow + 1) % 3); }
            if (key == Btn::R2) { exit(); return; }
            if (key == Btn::R1) {
                send(mSetupRow == 0 ? Action::START
                     : mSetupRow == 1 ? Action::TOGGLE_SCALE : Action::CYCLE_REST);
            }
            break;
        case Phase::PICK:
            if (key == Btn::L1) { send(Action::HARDER); }
            if (key == Btn::L2) { send(Action::EASIER); }
            if (key == Btn::R1) { send(Action::CLIMB); }
            if (key == Btn::R2) { mMenu = true; mMenuRow = 0; }
            break;
        case Phase::CLIMB:                     // top right = activity, bottom right = back
            if (key == Btn::R1) { send(Action::STOP); }
            if (key == Btn::R2) { send(Action::CANCEL); }
            break;
        case Phase::RESULT:
            if (key == Btn::R1) { send(Action::SENT); }
            if (key == Btn::R2) { send(Action::FAIL); }
            if (key == Btn::L1) { send(Action::KEEP_CLIMBING); }
            break;
        case Phase::REST:
            if (key == Btn::R1) { send(Action::NEXT); }
            if (key == Btn::R2) { send(Action::RETRY); }
            if (key == Btn::L1) { send(Action::UNDO); }
            if (key == Btn::L2) { mMenu = true; mMenuRow = 0; }
            break;
        case Phase::SUMMARY:
            if (key == Btn::R1) { send(Action::SAVE); exit(); return; }
            if (key == Btn::L1) { turnPage(-1); }
            if (key == Btn::L2) { turnPage(1); }
            if (key == Btn::R2) { send(Action::RESUME_SESSION); }
            break;
    }
    render();
}

void BlocApp::render()
{
    lv_obj_clean(mRoot);
    mTriCount    = 0;
    mStrokeCount = 0;
    if (mAnim == Anim::SENT) { drawSent(); return; }
    if (mAnim == Anim::FAIL) { drawFail(); return; }
    if (mAnim == Anim::GO)   { drawGo();   return; }
    if (mMenu) {
        drawMenu();
        return;
    }
    switch (mView.phase) {
        case Phase::SETUP:   drawSetup();   break;
        case Phase::PICK:    drawPick();    break;
        case Phase::CLIMB:   drawClimb();   break;
        case Phase::RESULT:  drawResult();  break;
        case Phase::REST:    drawRest();    break;
        case Phase::SUMMARY:
            if (mPage == 0)      { drawPyramid(); }
            else if (mPage == 1) { drawEffort(); }
            else                 { drawHistory(); }
            hint(mRoot, L1_AT, GREY);
            hint(mRoot, L2_AT, GREY);
            hint(mRoot, R1_AT, WHITE);
            hint(mRoot, R2_AT, DARK);
            break;
    }
}

void BlocApp::drawSetup()
{
    lv_obj_set_style_bg_color(mRoot, lv_color_hex(BLACK), 0);
    text(mRoot, 120, 40, "CLIMB", &mont_title, WHITE);
    char rest[8];
    mmss(rest, sizeof(rest), mView.restTotal);
    if (!mView.restTotal) {
        snprintf(rest, sizeof(rest), "Free");
    }
    static const char* const names[] = {"", "GRADES", "REST"};
    const char* const values[] = {"START", mView.scale == Bloc::Scale::V ? "V scale" : "Font", rest};
    for (int i = 0; i < 3; ++i) {
        const int  y        = 90 + i * 52;
        const bool selected = i == mSetupRow;
        if (selected) {
            box(mRoot, 32, y - 22, 176, 44, YELLOW, 22);
        }
        const uint32_t color = selected ? BLACK : WHITE;
        if (i == 0) {
            text(mRoot, 120, y, values[i], &poppins_20, color);
        } else {
            text(mRoot, 120, y - 10, names[i], &poppins_14, color);
            text(mRoot, 120, y + 9, values[i], &poppins_14, color);
        }
    }
    hint(mRoot, L1_AT, GREY);
    hint(mRoot, L2_AT, GREY);
    hint(mRoot, R1_AT, WHITE);
}

void BlocApp::drawPick()
{
    lv_obj_set_style_bg_color(mRoot, lv_color_hex(BLACK), 0);
    const int band = kBandOf[mView.grade];
    for (int i = 0; i < 7; ++i) {            // difficulty gauge, the current band is thick
        const int from = 232 + i * 11;
        arc(mRoot, 228, i == band ? 22 : 9, from, from + 9, kBand[i]);
    }
    chip(120, 62, "GRADE", GREY, BLACK);
    text(mRoot, 120, 116, Bloc::gradeName(mView.scale, mView.grade), &mont_big, WHITE);
    char b[20];
    snprintf(b, sizeof(b), "boulder %u", static_cast<unsigned>(mView.boulder));
    text(mRoot, 120, 168, b, &mont_head, CYAN);
    text(mRoot, 120, 202, "CLIMB  >", &mont_tag, GREY);
    hint(mRoot, L1_AT, GREY);
    hint(mRoot, L2_AT, GREY);
    hint(mRoot, R1_AT, WHITE);
    hint(mRoot, R2_AT, DARK);
}

void BlocApp::drawHrPill(int y)
{
    static const uint32_t fill[] = {DARK, GREY, CYAN, GREEN, ORANGE, RED};
    const uint8_t zone = mView.hr ? mView.hrZone : 0;
    box(mRoot, 74, y - 22, 92, 44, mView.phase == Phase::REST ? WHITE : BLACK, 22);
    box(mRoot, 77, y - 19, 86, 38, fill[zone], 19);
    char b[8] = "--";
    if (mView.hr) {
        snprintf(b, sizeof(b), "%u", static_cast<unsigned>(mView.hr));
    }
    text(mRoot, 120, y, b, &poppins_30, zone == 0 ? WHITE : BLACK);
}

void BlocApp::drawClimb()
{
    lv_obj_set_style_bg_color(mRoot, lv_color_hex(WHITE), 0);
    char b[16];
    text(mRoot, 120, 24, "CLIMB", &mont_head, BLACK);
    text(mRoot, 120, 55, Bloc::gradeName(mView.scale, mView.grade), &mont_head, BLUE);
    mmss(b, sizeof(b), mView.climbSec);
    clockText(mRoot, 120, 108, b, BLACK);
    drawHrPill(165);
    chip(182, 66, "STOP", BLACK, WHITE);
    chip(156, 202, "CANCEL", DARK, WHITE);
    hint(mRoot, R1_AT, BLACK);
    hint(mRoot, R2_AT, DARK);
}

void BlocApp::drawResult()
{
    lv_obj_set_style_bg_color(mRoot, lv_color_hex(DARK), 0);
    box(mRoot, 0, 0, 240, 120, GREEN);
    stroke(98, 46, 114, 62, 13, BLACK);              // tick
    stroke(114, 62, 146, 30, 13, BLACK);
    text(mRoot, 120, 96, "SENT", &mont_title, BLACK);
    text(mRoot, 120, 144, "FAIL", &mont_title, WHITE);
    stroke(105, 172, 135, 202, 11, WHITE);           // cross
    stroke(135, 172, 105, 202, 11, WHITE);
    box(mRoot, 14, 105, 62, 30, BLACK, 15);
    text(mRoot, 45, 120, Bloc::gradeName(mView.scale, mView.grade), &mont_head, WHITE);
    char spent[16];
    mmss(spent, sizeof(spent), mView.climbSec);
    box(mRoot, 164, 105, 62, 30, BLACK, 15);
    text(mRoot, 195, 120, spent, mView.climbSec < 600 ? &mont_head : &mont_tag, WHITE);
    hint(mRoot, L1_AT, BLACK);
    hint(mRoot, R1_AT, BLACK);
    hint(mRoot, R2_AT, WHITE);
}

void BlocApp::drawRest()
{
    const bool free = mView.restTotal == 0;
    const bool go   = !free && mView.restLeft == 0;
    lv_obj_set_style_bg_color(mRoot, lv_color_hex(BLACK), 0);
    arc(mRoot, 218, 12, 0, 360, go ? GREEN : DARK);
    if (!go) {
        // Free rest: the ring fills once a minute. Countdown: it empties.
        const int sweep = free ? (mView.restElapsed % 60) * 6
                               : 360 * mView.restLeft / mView.restTotal;
        if (sweep >= 360) {
            arc(mRoot, 218, 12, 0, 360, BLUE);
        } else if (sweep > 0) {
            arc(mRoot, 218, 12, 270, (270 + sweep) % 360, BLUE);
        }
    }
    text(mRoot, 120, 37, "BREAK", &mont_head, WHITE);
    text(mRoot, 120, 59, mView.lastSent ? "sent" : "failed", &mont_tag, GREY);
    char b[16];
    if (go) {
        text(mRoot, 120, 102, "GO!", &mont_big, WHITE);
    } else {
        mmss(b, sizeof(b), free ? mView.restElapsed : mView.restLeft);
        clockText(mRoot, 120, 102, b, WHITE);
    }
    drawHrPill(154);
    chip(164, 67, "NEXT", WHITE, BLACK);
    chip(155, 188, "RETRY", WHITE, BLACK);
    hint(mRoot, R1_AT, WHITE);
    hint(mRoot, R2_AT, WHITE);
}

void BlocApp::drawPyramid()
{
    const Bloc::Tally& t = mView.tally;
    lv_obj_set_style_bg_color(mRoot, lv_color_hex(BLACK), 0);
    text(mRoot, 120, 22, "SESSION", &mont_head, WHITE);

    // The five hardest grades tried, hardest on top: filled = sent, outline = failed.
    const int limit = mAnim == Anim::BUILD ? mFrame : 255;   // blocks shown so far
    int row = 0;
    for (int g = Bloc::kGrades - 1; g >= 0 && row < 5; --g) {
        const int sends = t.sends[g], fails = t.fails[g];
        if (!sends && !fails) {
            continue;
        }
        const int      y     = 42 + row * 27;
        const uint32_t color = kBand[kBandOf[g]];
        const int      total = sends + fails;
        const int      shown = total > 6 ? 6 : total;
        const int      x0    = 142 - shown * 11;
        text(mRoot, 56, y + 11, Bloc::gradeName(mView.scale, static_cast<uint8_t>(g)), &mont_head, WHITE);
        for (int k = 0; k < shown && k < limit - row * 2; ++k) {
            box(mRoot, x0 + k * 22, y, 20, 22, color);
            if (k >= sends) {
                box(mRoot, x0 + k * 22 + 3, y + 3, 14, 16, BLACK);
            }
        }
        if (total > shown) {
            char more[8];
            snprintf(more, sizeof(more), "+%d", total - shown);
            text(mRoot, x0 + shown * 22 + 13, y + 11, more, &poppins_14, WHITE);
        }
        ++row;
    }

    char b[40];
    const int best = t.best();
    snprintf(b, sizeof(b), "%u sent / %u", static_cast<unsigned>(t.totalSends()),
             static_cast<unsigned>(t.attempts()));
    text(mRoot, 120, 184, b, &mont_head, WHITE);
    char bpm[16] = "";
    if (mView.hrAvg) {
        snprintf(bpm, sizeof(bpm), "  %u bpm", static_cast<unsigned>(mView.hrAvg));
    }
    snprintf(b, sizeof(b), "%u min%s", static_cast<unsigned>(mView.durationSec / 60), bpm);
    text(mRoot, 120, 205, b, &mont_tag, YELLOW);
    (void)best;
    text(mRoot, 120, 222, "MORE  v", &mont_tag, GREY);
}

uint8_t BlocApp::pages() const
{
    return static_cast<uint8_t>(2 + (mView.logged + CustomMessage::kRows - 1) / CustomMessage::kRows);
}

void BlocApp::turnPage(int step)
{
    mPage = static_cast<uint8_t>((mPage + pages() + step) % pages());
    if (mPage >= 2) {
        SDK::send_msg<CustomMessage::ActionMsg>(
            mKernel, Action::HISTORY, static_cast<uint8_t>((mPage - 2) * CustomMessage::kRows));
    }
}

void BlocApp::drawEffort()
{
    lv_obj_set_style_bg_color(mRoot, lv_color_hex(BLACK), 0);
    text(mRoot, 120, 28, "EFFORT", &mont_head, WHITE);
    char b[24];
    snprintf(b, sizeof(b), "%u", static_cast<unsigned>(mView.kcal));
    text(mRoot, 120, 66, b, &mont_big, YELLOW);
    text(mRoot, 120, 100, "kcal (estimate)", &poppins_14, GREY);

    text(mRoot, 74, 126, "ON WALL", &poppins_14, GREY);
    mmss(b, sizeof(b), mView.climbTotal);
    text(mRoot, 74, 148, b, &poppins_20, WHITE);
    text(mRoot, 166, 126, "TOTAL", &poppins_14, GREY);
    mmss(b, sizeof(b), mView.durationSec);
    text(mRoot, 166, 148, b, &poppins_20, WHITE);

    text(mRoot, 74, 176, "AVG BPM", &poppins_14, GREY);
    snprintf(b, sizeof(b), mView.hrAvg ? "%u" : "--", static_cast<unsigned>(mView.hrAvg));
    text(mRoot, 74, 198, b, &poppins_20, WHITE);
    text(mRoot, 166, 176, "MAX BPM", &poppins_14, GREY);
    snprintf(b, sizeof(b), mView.hrMax ? "%u" : "--", static_cast<unsigned>(mView.hrMax));
    text(mRoot, 166, 198, b, &poppins_20, WHITE);
}

void BlocApp::drawHistory()
{
    lv_obj_set_style_bg_color(mRoot, lv_color_hex(BLACK), 0);
    char b[24];
    snprintf(b, sizeof(b), "HISTORY %u/%u", static_cast<unsigned>(mPage - 1),
             static_cast<unsigned>(pages() - 2));
    text(mRoot, 120, 33, b, &mont_head, WHITE);
    for (int i = 0; i < CustomMessage::kRows; ++i) {
        const int n = (mPage - 2) * CustomMessage::kRows + i;
        if (n >= mView.logged || mView.firstRow + i != n) {
            continue;                       // past the end, or page not received yet
        }
        const Bloc::Attempt& a = mView.rows[i];
        const int y = 64 + i * 32;
        snprintf(b, sizeof(b), "#%u", static_cast<unsigned>(a.boulder));
        text(mRoot, 46, y, b, &poppins_14, GREY);
        text(mRoot, 87, y, Bloc::gradeName(mView.scale, a.grade), &mont_head, WHITE);
        box(mRoot, 116, y - 11, 40, 22, a.sent ? GREEN : DARK, 11);
        text(mRoot, 136, y, a.sent ? "OK" : "X", &poppins_14, a.sent ? BLACK : WHITE);
        mmss(b, sizeof(b), a.seconds);
        text(mRoot, 184, y, b, &poppins_14, WHITE);
    }
}

void BlocApp::drawMenu()
{
    lv_obj_set_style_bg_color(mRoot, lv_color_hex(BLACK), 0);
    text(mRoot, 120, 38, "PAUSE", &mont_head, WHITE);
    static const char* const rows[] = {"Resume", "Finish", "Discard"};
    for (int i = 0; i < 3; ++i) {
        const int y = 82 + i * 46;
        if (i == mMenuRow) {
            box(mRoot, 30, y - 20, 180, 40, i == 2 ? RED : YELLOW, 20);
        }
        text(mRoot, 120, y, rows[i], &poppins_20, i == mMenuRow ? BLACK : WHITE);
    }
    hint(mRoot, L1_AT, GREY);
    hint(mRoot, L2_AT, GREY);
    hint(mRoot, R1_AT, YELLOW);
    hint(mRoot, R2_AT, GREY);
}

void BlocApp::triangleCb(lv_event_t* e)
{
    const auto* t = static_cast<const Triangle*>(lv_event_get_user_data(e));
    lv_draw_triangle_dsc_t dsc;
    lv_draw_triangle_dsc_init(&dsc);
    dsc.color = lv_color_hex(t->color);
    dsc.opa   = LV_OPA_COVER;
    for (int i = 0; i < 3; ++i) {
        dsc.p[i].x = t->x[i];
        dsc.p[i].y = t->y[i];
    }
    lv_draw_triangle(lv_event_get_layer(e), &dsc);
}

void BlocApp::triangle(int x0, int y0, int x1, int y1, int x2, int y2, uint32_t color)
{
    if (mTriCount >= kTriangles) {
        return;
    }
    Triangle& t = mTri[mTriCount++];
    t = {{static_cast<int16_t>(x0), static_cast<int16_t>(x1), static_cast<int16_t>(x2)},
         {static_cast<int16_t>(y0), static_cast<int16_t>(y1), static_cast<int16_t>(y2)}, color};
    lv_obj_t* o = lv_obj_create(mRoot);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, 240, 240);
    lv_obj_add_event_cb(o, &BlocApp::triangleCb, LV_EVENT_DRAW_MAIN, &t);
}

// Slanted label: a rectangle with a slanted end on each side.
void BlocApp::chip(int cx, int cy, const char* str, uint32_t fill, uint32_t ink)
{
    lv_point_t size;
    lv_text_get_size(&size, str, &mont_tag, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    const int half = size.x / 2 + 6, h = 8, lean = 3;
    box(mRoot, cx - half + lean, cy - h, 2 * (half - lean), 2 * h, fill);
    triangle(cx - half + lean, cy - h, cx - half + lean, cy + h, cx - half - lean, cy + h, fill);
    triangle(cx + half - lean, cy - h, cx + half + lean, cy - h, cx + half - lean, cy + h, fill);
    text(mRoot, cx, cy, str, &mont_tag, ink);
}

// A slanted speed line.
void BlocApp::stripe(int x, int y, uint32_t color)
{
    box(mRoot, x + 8, y, 30, 7, color);
    triangle(x + 8, y, x + 8, y + 7, x, y + 7, color);
    triangle(x + 38, y, x + 46, y, x + 38, y + 7, color);
}

void BlocApp::stroke(int x0, int y0, int x1, int y1, int width, uint32_t color)
{
    if (mStrokeCount >= kStrokes) {
        return;
    }
    lv_point_precise_t* p = mPts[mStrokeCount++];
    p[0] = {static_cast<lv_value_precise_t>(x0), static_cast<lv_value_precise_t>(y0)};
    p[1] = {static_cast<lv_value_precise_t>(x1), static_cast<lv_value_precise_t>(y1)};
    lv_obj_t* l = lv_line_create(mRoot);
    lv_obj_remove_style_all(l);
    lv_line_set_points(l, p, 2);
    lv_obj_set_style_line_width(l, width, 0);
    lv_obj_set_style_line_color(l, lv_color_hex(color), 0);
    lv_obj_set_style_line_rounded(l, true, 0);
}

// Stick figure around its hips (x, y). Poses: 0 and 1 climbing, 2 on top, 3 falling.
void BlocApp::climber(int x, int y, int pose, uint32_t color)
{
    // head, then the ends of: left arm, right arm, left leg, right leg
    static constexpr int8_t k[4][5][2] = {
        {{0, -35}, {-17, -46}, {16, -22}, {-16, 14}, {10, 26}},
        {{0, -35}, {-16, -22}, {17, -46}, {-10, 26}, {16, 14}},
        {{0, -35}, {-18, -44}, {18, -44}, {-9, 26}, {9, 26}},
        {{5, -33}, {-20, -36}, {24, -28}, {-23, 9}, {17, 21}},
    };
    const auto& q = k[pose];
    dot(mRoot, x + q[0][0], y + q[0][1], 8, color);
    stroke(x, y, x, y - 23, 8, color);
    for (int i = 1; i <= 2; ++i) {
        stroke(x, y - 21, x + q[i][0], y + q[i][1], 7, color);
    }
    for (int i = 3; i <= 4; ++i) {
        stroke(x, y, x + q[i][0], y + q[i][1], 7, color);
    }
}

// Up the holds, then both arms in the air.
void BlocApp::drawSent()
{
    lv_obj_set_style_bg_color(mRoot, lv_color_hex(GREEN), 0);
    static constexpr int16_t holds[][2] = {{86, 128}, {152, 112}, {90, 84}, {154, 62}, {94, 46}};
    for (const auto& h : holds) {
        dot(mRoot, h[0], h[1], 6, YELLOW);
    }
    const bool top = mFrame >= 14;
    const int  y   = top ? 82 : 122 - mFrame * 3;
    climber(120, y, top ? 2 : (mFrame / 3) % 2, BLACK);
    if (top) {
        for (int i = 0; i < 2; ++i) {               // speed lines rising on each side
            const int rise = ((mFrame - 14) * 9 + i * 45) % 90;
            stripe(24, 140 - rise, WHITE);
            stripe(170, 140 - rise, WHITE);
        }
    }
    if (top) {                                      // the word arrives at the top
        const int slide = mFrame < 19 ? (19 - mFrame) * 30 : 0;
        text(mRoot, 120 - slide, 168, "SENT!", &mont_title, WHITE);
    }
    chip(120, 204, Bloc::gradeName(mView.scale, mView.grade), BLACK, WHITE);
}

// Off the wall, onto the pad.
void BlocApp::drawFail()
{
    lv_obj_set_style_bg_color(mRoot, lv_color_hex(BLACK), 0);
    dot(mRoot, 82, 52, 6, DARK);
    dot(mRoot, 158, 40, 6, DARK);
    const int  drop   = 62 + mFrame * mFrame * 2;
    const bool landed = drop >= 108;
    const int  shake  = landed && mFrame < 12 ? (mFrame % 2 ? 3 : -3) : 0;
    box(mRoot, 56 + shake, 132, 128, 14, RED, 7);                 // crash pad
    climber(120 + shake, landed ? 108 : drop, 3, WHITE);
    text(mRoot, 120 + shake, 173, "NOT YET", &mont_title, WHITE);
    chip(120, 205, Bloc::gradeName(mView.scale, mView.grade), GREY, BLACK);
}

// The chosen rest is over.
void BlocApp::drawGo()
{
    lv_obj_set_style_bg_color(mRoot, lv_color_hex(YELLOW), 0);
    for (int i = 0; i < 6; ++i) {
        const int x = (i * 53 + mFrame * 14) % 320 - 60;
        stripe(x, i < 3 ? 26 + i * 22 : 92 + i * 22, ORANGE);
    }
    const int beat = (mFrame / 3) % 2 ? 4 : 0;
    text(mRoot, 120, 120 - beat, "GO!", &mont_big, BLACK);
}
