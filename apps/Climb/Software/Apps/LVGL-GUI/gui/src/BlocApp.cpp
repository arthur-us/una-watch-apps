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

using CustomMessage::Action;
using CustomMessage::Phase;
namespace Btn = SDK::GUI::Button;

LV_FONT_DECLARE(poppins_66)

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

void line(lv_obj_t* parent, int x0, int y0, int x1, int y1, int width, uint32_t color)
{
    // Thick stroke drawn as overlapping dots: no point storage to keep alive.
    for (int i = 0; i <= 24; ++i) {
        dot(parent, x0 + (x1 - x0) * i / 24, y0 + (y1 - y0) * i / 24, width / 2, color);
    }
}

// One colour per difficulty band, easiest to hardest.
constexpr uint32_t kBand[] = {GREEN, CYAN, BLUE, YELLOW, ORANGE, RED, WHITE};
constexpr int      kBandOf[Bloc::kGrades] = {0, 0, 0, 1, 2, 3, 3, 4, 4, 4, 5, 5, 5, 6, 6, 6};

void mmss(char* out, size_t size, unsigned seconds)
{
    snprintf(out, size, "%u:%02u", seconds / 60, seconds % 60);
}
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
    mView = static_cast<CustomMessage::StateMsg*>(msg)->view;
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
    text(mRoot, 120, 40, "CLIMB", &poppins_30, WHITE);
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
    text(mRoot, 120, 64, "GRADE", &poppins_14, GREY);
    text(mRoot, 120, 116, Bloc::gradeName(mView.scale, mView.grade), &poppins_66, WHITE);
    char b[20];
    snprintf(b, sizeof(b), "boulder %u", static_cast<unsigned>(mView.boulder));
    text(mRoot, 120, 168, b, &poppins_20, CYAN);
    text(mRoot, 120, 202, "CLIMB  >", &poppins_14, GREY);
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
    text(mRoot, 120, 24, "CLIMB", &poppins_20, BLACK);
    text(mRoot, 120, 55, Bloc::gradeName(mView.scale, mView.grade), &poppins_30, BLUE);
    mmss(b, sizeof(b), mView.climbSec);
    text(mRoot, 120, 108, b, &poppins_66, BLACK);
    drawHrPill(165);
    text(mRoot, 182, 68, "STOP", &poppins_14, BLACK);
    text(mRoot, 162, 202, "CANCEL", &poppins_14, DARK);
    hint(mRoot, R1_AT, BLACK);
    hint(mRoot, R2_AT, DARK);
}

void BlocApp::drawResult()
{
    lv_obj_set_style_bg_color(mRoot, lv_color_hex(DARK), 0);
    box(mRoot, 0, 0, 240, 120, GREEN);
    line(mRoot, 98, 46, 114, 62, 13, BLACK);         // tick
    line(mRoot, 114, 62, 146, 30, 13, BLACK);
    text(mRoot, 120, 96, "SENT", &poppins_30, BLACK);
    text(mRoot, 120, 144, "FAIL", &poppins_30, WHITE);
    line(mRoot, 105, 172, 135, 202, 11, WHITE);      // cross
    line(mRoot, 135, 172, 105, 202, 11, WHITE);
    box(mRoot, 14, 105, 62, 30, BLACK, 15);
    text(mRoot, 45, 120, Bloc::gradeName(mView.scale, mView.grade), &poppins_20, WHITE);
    char spent[16];
    mmss(spent, sizeof(spent), mView.climbSec);
    box(mRoot, 164, 105, 62, 30, BLACK, 15);
    text(mRoot, 195, 120, spent, &poppins_20, WHITE);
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
    text(mRoot, 120, 37, "BREAK", &poppins_20, WHITE);
    text(mRoot, 120, 59, mView.lastSent ? "sent" : "failed", &poppins_14, GREY);
    char b[16];
    if (go) {
        text(mRoot, 120, 100, "GO!", &poppins_66, WHITE);
    } else {
        mmss(b, sizeof(b), free ? mView.restElapsed : mView.restLeft);
        text(mRoot, 120, 100, b, &poppins_66, WHITE);
    }
    drawHrPill(154);
    text(mRoot, 171, 62, "NEXT", &poppins_14, WHITE);
    text(mRoot, 162, 189, "RETRY", &poppins_14, WHITE);
    hint(mRoot, R1_AT, WHITE);
    hint(mRoot, R2_AT, WHITE);
}

void BlocApp::drawPyramid()
{
    const Bloc::Tally& t = mView.tally;
    lv_obj_set_style_bg_color(mRoot, lv_color_hex(BLACK), 0);
    text(mRoot, 120, 24, "SESSION", &poppins_14, GREY);

    // The five hardest grades tried, hardest on top: filled = sent, outline = failed.
    int row = 0;
    for (int g = Bloc::kGrades - 1; g >= 0 && row < 5; --g) {
        const int sends = t.sends[g], fails = t.fails[g];
        if (!sends && !fails) {
            continue;
        }
        const int      y     = 40 + row * 27;
        const uint32_t color = kBand[kBandOf[g]];
        const int      total = sends + fails;
        const int      shown = total > 6 ? 6 : total;
        const int      x0    = 142 - shown * 11;
        text(mRoot, 54, y + 11, Bloc::gradeName(mView.scale, static_cast<uint8_t>(g)), &poppins_14, WHITE);
        for (int k = 0; k < shown; ++k) {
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
    text(mRoot, 120, 184, b, &poppins_20, WHITE);
    char bpm[16] = "";
    if (mView.hrAvg) {
        snprintf(bpm, sizeof(bpm), "  %u bpm", static_cast<unsigned>(mView.hrAvg));
    }
    snprintf(b, sizeof(b), "%u min%s", static_cast<unsigned>(mView.durationSec / 60), bpm);
    text(mRoot, 120, 204, b, &poppins_14, YELLOW);
    (void)best;
    text(mRoot, 120, 223, "MORE  v", &poppins_14, GREY);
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
    text(mRoot, 120, 28, "EFFORT", &poppins_14, GREY);
    char b[24];
    snprintf(b, sizeof(b), "%u", static_cast<unsigned>(mView.kcal));
    text(mRoot, 120, 66, b, &poppins_50, YELLOW);
    text(mRoot, 120, 98, "kcal (estimate)", &poppins_14, GREY);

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
    text(mRoot, 120, 28, b, &poppins_14, GREY);
    for (int i = 0; i < CustomMessage::kRows; ++i) {
        const int n = (mPage - 2) * CustomMessage::kRows + i;
        if (n >= mView.logged || mView.firstRow + i != n) {
            continue;                       // past the end, or page not received yet
        }
        const Bloc::Attempt& a = mView.rows[i];
        const int y = 62 + i * 32;
        snprintf(b, sizeof(b), "#%u", static_cast<unsigned>(a.boulder));
        text(mRoot, 46, y, b, &poppins_14, GREY);
        text(mRoot, 87, y, Bloc::gradeName(mView.scale, a.grade), &poppins_20, WHITE);
        box(mRoot, 116, y - 11, 40, 22, a.sent ? GREEN : DARK, 11);
        text(mRoot, 136, y, a.sent ? "OK" : "X", &poppins_14, a.sent ? BLACK : WHITE);
        mmss(b, sizeof(b), a.seconds);
        text(mRoot, 184, y, b, &poppins_14, WHITE);
    }
}

void BlocApp::drawMenu()
{
    lv_obj_set_style_bg_color(mRoot, lv_color_hex(BLACK), 0);
    text(mRoot, 120, 40, "PAUSE", &poppins_14, GREY);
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
