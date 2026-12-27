#include "gui/App.hpp"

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

namespace {
// Only the panel's 64 colours: every channel is 00, 55, AA or FF.
constexpr uint32_t WHITE = 0xFFFFFF, BLACK = 0x000000, YELLOW = 0xFFFF00, RED = 0xFF0000,
                   ORANGE = 0xFF5500, GREEN = 0x00AA00, CYAN = 0x00FFFF, GREY = 0xAAAAAA,
                   DARK = 0x555555, COURT = 0x0055AA, BLUE = 0x0055FF;

// Court colours: background, lines and their side, our side.
struct Palette { uint32_t bg, ink, us, serverDot; };
Palette paletteOf(CustomMessage::Court c)
{
    switch (c) {
        case CustomMessage::Court::BLACK: return {BLACK, WHITE, YELLOW, BLACK};
        case CustomMessage::Court::WHITE: return {WHITE, BLACK, BLUE, WHITE};
        default:                          return {COURT, WHITE, YELLOW, BLACK};
    }
}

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

void number(lv_obj_t* p, int cx, int cy, unsigned v, const lv_font_t* f, uint32_t c)
{
    char b[8];
    snprintf(b, sizeof(b), "%u", v);
    text(p, cx, cy, b, f, c);
}

const char* pointText(const Padel::State& s, int team)
{
    static char tb[2][4];
    const uint8_t mine = s.points[team], theirs = s.points[1 - team];
    if (s.tieBreak) {
        snprintf(tb[team], sizeof(tb[team]), "%u", static_cast<unsigned>(mine));
        return tb[team];
    }
    if (mine == 4) { return "AD"; }
    static const char* const names[] = {"0", "15", "30", "40"};
    (void)theirs;
    return names[mine > 3 ? 3 : mine];
}
}  // namespace

PadelApp::PadelApp()
    : mKernel(SDK::KernelProviderGUI::GetInstance().getKernel())
{
    SDK::LVGL::Port::GetInstance().setCustomMessageHandler(this);
    mRoot = lv_obj_create(nullptr);
    lv_obj_remove_style_all(mRoot);
    lv_obj_set_style_bg_opa(mRoot, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(mRoot, &PadelApp::keyCb, LV_EVENT_KEY, this);
    lv_screen_load(mRoot);
    render();
}

bool PadelApp::customMessageHandler(SDK::MessageBase* msg)
{
    if (msg->getType() != CustomMessage::STATE) {
        return false;
    }
    mView = static_cast<CustomMessage::StateMsg*>(msg)->view;

    if (mView.phase != Phase::PLAYING) {
        closeOverlay();
    } else if (mView.eventSeq != mSeenSeq && mView.score.event != Padel::NONE) {
        closeOverlay();
        mOverlay = mView.score.event == Padel::GOLDEN_POINT ? Overlay::GOLDEN : Overlay::SIDES;
        mTimer   = lv_timer_create(&PadelApp::alertDoneCb, 2500, this);
        lv_timer_set_repeat_count(mTimer, 1);
    }
    mSeenSeq = mView.eventSeq;
    render();
    return true;
}

void PadelApp::alertDoneCb(lv_timer_t* t)
{
    auto* self   = static_cast<PadelApp*>(lv_timer_get_user_data(t));
    self->mTimer = nullptr;            // LVGL deletes a one-shot timer itself
    self->mOverlay = Overlay::NONE;
    self->render();
}

void PadelApp::closeOverlay()
{
    if (mTimer) {
        lv_timer_delete(mTimer);
        mTimer = nullptr;
    }
    mOverlay = Overlay::NONE;
}

void PadelApp::keyCb(lv_event_t* e)
{
    static_cast<PadelApp*>(lv_event_get_user_data(e))->onKey(static_cast<uint8_t>(lv_event_get_key(e)));
}

void PadelApp::send(Action action)
{
    SDK::send_msg<CustomMessage::ActionMsg>(mKernel, action, mView.goldenRule, mView.firstServer,
                                            mView.court);
}

void PadelApp::exit()
{
    SDK::LVGL::Port::GetInstance().setCustomMessageHandler(nullptr);
    mKernel.sys.exit();
}

void PadelApp::onKey(uint8_t key)
{
    if (key != Btn::L1 && key != Btn::L2 && key != Btn::R1 && key != Btn::R2) {
        return;                        // clicks only
    }
    if (mOverlay == Overlay::GOLDEN || mOverlay == Overlay::SIDES) {
        closeOverlay();                // any button dismisses an alert...
        if (key == Btn::L1) { send(Action::POINT_THEM); }   // ...and a point still counts
        if (key == Btn::L2) { send(Action::POINT_US); }
    } else if (mOverlay == Overlay::MENU) {
        if (key == Btn::L1 || key == Btn::L2) {
            mMenuRow = static_cast<uint8_t>((mMenuRow + (key == Btn::L1 ? 2 : 1)) % 3);
        } else if (key == Btn::R2) {
            mOverlay = Overlay::NONE;
        } else {
            mOverlay = Overlay::NONE;
            if (mMenuRow == 1) { mPage = 0; send(Action::FINISH); }
            if (mMenuRow == 2) { send(Action::DISCARD); exit(); return; }
        }
    } else if (mView.phase == Phase::SETUP) {
        // L1 / L2 move, R1 starts or changes the selected setting.
        if (key == Btn::L1) { mSetupRow = static_cast<uint8_t>((mSetupRow + 3) % 4); }
        if (key == Btn::L2) { mSetupRow = static_cast<uint8_t>((mSetupRow + 1) % 4); }
        if (key == Btn::R2) { exit(); return; }
        if (key == Btn::R1) {
            if (mSetupRow == 0) {
                send(Action::START);
            } else {
                if (mSetupRow == 1) {
                    mView.court = static_cast<CustomMessage::Court>((static_cast<int>(mView.court) + 1) % 3);
                }
                if (mSetupRow == 2) { mView.goldenRule ^= 1; }
                if (mSetupRow == 3) { mView.firstServer ^= 1; }
                send(Action::SETTINGS);
            }
        }
    } else if (mView.phase == Phase::PLAYING) {
        // Left scores, top for them and bottom for us, like the court drawing.
        // Right keeps the watch's habit: top = activity menu, bottom = back.
        if (key == Btn::L1) { send(Action::POINT_THEM); }
        if (key == Btn::L2) { send(Action::POINT_US); }
        if (key == Btn::R1) { mOverlay = Overlay::MENU; mMenuRow = 0; }
        if (key == Btn::R2) { send(Action::UNDO); }
    } else {
        if (key == Btn::L1) { mPage = static_cast<uint8_t>((mPage + 2) % 3); }
        if (key == Btn::L2) { mPage = static_cast<uint8_t>((mPage + 1) % 3); }
        if (key == Btn::R2) {           // back: reopen the match
            send(mView.score.over ? Action::UNDO : Action::RESUME_MATCH);
        }
        if (key == Btn::R1) { send(Action::SAVE); exit(); return; }
    }
    render();
}

void PadelApp::render()
{
    lv_obj_clean(mRoot);
    if (mOverlay == Overlay::GOLDEN)        { drawGolden(); }
    else if (mOverlay == Overlay::SIDES)    { drawSides(); }
    else if (mOverlay == Overlay::MENU)     { drawMenu(); }
    else if (mView.phase == Phase::SETUP)   { drawSetup(); }
    else if (mView.phase == Phase::PLAYING) { drawCourt(); }
    else {
        if (mPage == 0)      { drawSummary(); }
        else if (mPage == 1) { drawPointStats(); }
        else                 { drawEffort(); }
        hint(mRoot, L1_AT, DARK);
        hint(mRoot, L2_AT, DARK);
        hint(mRoot, R1_AT, BLACK);
        hint(mRoot, R2_AT, DARK);
    }
    // The key events go to the screen itself, which survives the clean.
}

void PadelApp::drawSetup()
{
    const Palette pal = paletteOf(mView.court);
    lv_obj_set_style_bg_color(mRoot, lv_color_hex(pal.bg), 0);
    text(mRoot, 120, 36, "PADEL", &poppins_30, pal.ink);

    static const char* const courts[] = {"Blue", "Black", "White"};
    static const char* const names[]  = {"", "COURT", "DEUCE", "FIRST SERVE"};
    const char* const values[] = {"START", courts[static_cast<int>(mView.court)],
                                  mView.goldenRule ? "Golden point" : "Advantage",
                                  mView.firstServer ? "Them" : "Us"};
    for (int i = 0; i < 4; ++i) {
        const int  y        = 76 + i * 42;
        const bool selected = i == mSetupRow;
        if (selected) {
            box(mRoot, 32, y - 19, 176, 38, pal.us, 19);
        }
        const uint32_t color = selected ? pal.serverDot : pal.ink;
        if (i == 0) {
            text(mRoot, 120, y, values[i], &poppins_20, color);
        } else {
            text(mRoot, 120, y - 9, names[i], &poppins_14, color);
            text(mRoot, 120, y + 8, values[i], &poppins_14, color);
        }
    }
    const uint32_t mark = mView.court == CustomMessage::Court::WHITE ? DARK : GREY;
    hint(mRoot, L1_AT, mark);
    hint(mRoot, L2_AT, mark);
    hint(mRoot, R1_AT, pal.ink);
}

void PadelApp::drawCourt()
{
    const Padel::State& s   = mView.score;
    const Palette       pal = paletteOf(mView.court);
    lv_obj_set_style_bg_color(mRoot, lv_color_hex(pal.bg), 0);

    // Seen from our side, serving diagonally: our right goes to their right,
    // which is the left of the screen.
    const bool weServe = s.server == Padel::US;
    const bool right   = s.serveFromRight();
    const int  serverX = (weServe == right) ? 157 : 83;
    const int  serverY = weServe ? 154 : 86;
    const int  targetX = (weServe == right) ? 48 : 120;
    const bool golden  = s.isGoldenPoint(mView.goldenRule != 0);

    box(mRoot, golden ? 48 : targetX, weServe ? 62 : 123, golden ? 144 : 72, 55, pal.us);
    box(mRoot, 46, 60, 148, 3, pal.ink);
    box(mRoot, 46, 177, 148, 3, pal.ink);
    box(mRoot, 46, 62, 3, 116, pal.ink);
    box(mRoot, 191, 62, 3, 116, pal.ink);
    box(mRoot, 119, 62, 2, 116, pal.ink);
    box(mRoot, 0, 117, 240, 6, pal.ink);

    dot(mRoot, serverX, serverY, 13, weServe ? pal.us : pal.ink);
    dot(mRoot, serverX, serverY, 5, pal.serverDot);

    text(mRoot, 120, 33, pointText(s, Padel::THEM), &poppins_50, pal.ink);
    text(mRoot, 120, 209, pointText(s, Padel::US), &poppins_50, pal.us);

    text(mRoot, 215, 86, "GAME", &poppins_14, pal.ink);
    number(mRoot, 215, 103, s.games[Padel::THEM], &poppins_30, pal.ink);
    number(mRoot, 215, 142, s.games[Padel::US], &poppins_30, pal.us);
    text(mRoot, 24, 86, "SET", &poppins_14, pal.ink);
    number(mRoot, 24, 103, s.sets[Padel::THEM], &poppins_30, pal.ink);
    number(mRoot, 24, 142, s.sets[Padel::US], &poppins_30, pal.us);
    if (s.tieBreak) {
        text(mRoot, 120, 167, "TIE-BREAK", &poppins_14, pal.ink);
    }

    // Heart rate on the net: the whole pill takes the colour of the zone.
    static const uint32_t fill[] = {DARK, GREY, CYAN, GREEN, ORANGE, RED};
    const uint8_t zone = mView.hr ? mView.hrZone : 0;
    box(mRoot, 77, 99, 86, 42, pal.ink, 21);                 // rim
    box(mRoot, 80, 102, 80, 36, fill[zone], 18);
    char bpm[8] = "--";
    if (mView.hr) {
        snprintf(bpm, sizeof(bpm), "%u", static_cast<unsigned>(mView.hr));
    }
    text(mRoot, 120, 120, bpm, &poppins_30, zone == 0 ? WHITE : BLACK);

    hint(mRoot, L1_AT, pal.ink);                              // their point
    hint(mRoot, L2_AT, pal.us);                               // our point
    const uint32_t mark = mView.court == CustomMessage::Court::WHITE ? DARK : GREY;
    hint(mRoot, R1_AT, mark);                                 // menu
    hint(mRoot, R2_AT, mark);                                 // undo
}

void PadelApp::drawGolden()
{
    lv_obj_set_style_bg_color(mRoot, lv_color_hex(YELLOW), 0);
    text(mRoot, 120, 46, "40 - 40", &poppins_30, BLACK);
    dot(mRoot, 120, 108, 32, BLACK);
    dot(mRoot, 120, 108, 12, YELLOW);
    text(mRoot, 120, 167, "GOLDEN", &poppins_30, BLACK);
    text(mRoot, 120, 199, "POINT", &poppins_30, BLACK);
}

void PadelApp::drawSides()
{
    lv_obj_set_style_bg_color(mRoot, lv_color_hex(BLACK), 0);
    text(mRoot, 120, 60, "CHANGE", &poppins_30, CYAN);
    text(mRoot, 120, 93, "SIDES", &poppins_30, CYAN);
    for (int i = 0; i < 14; ++i) {                 // arrows built from bars
        box(mRoot, 85 - i, 120 + i, 2 * i + 2, 1, WHITE);
        box(mRoot, 155 - i, 176 - i, 2 * i + 2, 1, YELLOW);
    }
    box(mRoot, 78, 134, 16, 42, WHITE);
    box(mRoot, 148, 121, 16, 42, YELLOW);
    char b[16];
    snprintf(b, sizeof(b), "%u - %u", static_cast<unsigned>(mView.score.games[Padel::US]),
             static_cast<unsigned>(mView.score.games[Padel::THEM]));
    text(mRoot, 120, 204, b, &poppins_20, WHITE);
}

void PadelApp::drawMenu()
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

void PadelApp::drawSummary()
{
    const Padel::State& s = mView.score;
    lv_obj_set_style_bg_color(mRoot, lv_color_hex(WHITE), 0);
    const char* title = !s.over ? "MATCH"
                      : s.sets[Padel::US] > s.sets[Padel::THEM] ? "VICTORY" : "DEFEAT";
    text(mRoot, 120, 34, title, &poppins_20, BLACK);

    // Finished sets, then the one still in play if the match was cut short.
    const int done = s.setsPlayed();
    const int n    = done + ((!s.over && done < 3) ? 1 : 0);
    for (int i = 0; i < n; ++i) {
        const int cx    = 120 - (n - 1) * 29 + i * 58;
        const int us    = i < done ? s.history[i][Padel::US] : s.games[Padel::US];
        const int them  = i < done ? s.history[i][Padel::THEM] : s.games[Padel::THEM];
        const bool won  = us > them;
        box(mRoot, cx - 24, 52, 48, 74, won ? BLACK : DARK, 6);
        number(mRoot, cx, 74, us, &poppins_30, won ? YELLOW : WHITE);
        number(mRoot, cx, 107, them, &poppins_20, WHITE);
    }

    char b[24];
    const unsigned min = static_cast<unsigned>(mView.durationSec / 60);
    if (min >= 60) {
        snprintf(b, sizeof(b), "%u h %02u", min / 60, min % 60);
    } else {
        snprintf(b, sizeof(b), "%u min", min);
    }
    text(mRoot, 120, 143, b, &poppins_20, BLACK);

    for (int i = 0; i < CustomMessage::kHrBars; ++i) {
        const int bpm = mView.hrBars[i];
        if (!bpm) {
            continue;
        }
        int h = (bpm - 80) / 3;
        h = h < 4 ? 4 : (h > 32 ? 32 : h);
        box(mRoot, 54 + i * 11, 190 - h, 9, h, bpm >= 160 ? RED : bpm >= 135 ? ORANGE : GREEN);
    }
    text(mRoot, 120, 208, "MORE  v", &poppins_14, DARK);
}

void PadelApp::drawPointStats()
{
    const Padel::State& s = mView.score;
    lv_obj_set_style_bg_color(mRoot, lv_color_hex(WHITE), 0);
    text(mRoot, 120, 28, "US  -  THEM", &poppins_14, DARK);
    char b[24];
    const auto row = [&](int y, const char* name, const char* value) {
        text(mRoot, 120, y, name, &poppins_14, DARK);
        text(mRoot, 120, y + 22, value, &poppins_20, BLACK);
    };
    snprintf(b, sizeof(b), "%u  -  %u", static_cast<unsigned>(s.won[0]), static_cast<unsigned>(s.won[1]));
    row(52, "POINTS WON", b);
    snprintf(b, sizeof(b), "%u  -  %u", static_cast<unsigned>(s.totalGames[0]),
             static_cast<unsigned>(s.totalGames[1]));
    row(97, "GAMES WON", b);
    snprintf(b, sizeof(b), "%u  -  %u", static_cast<unsigned>(s.best[0]), static_cast<unsigned>(s.best[1]));
    row(142, "BEST STREAK", b);
    if (s.servePlayed) {
        snprintf(b, sizeof(b), "%u %%", static_cast<unsigned>(100u * s.serveWon / s.servePlayed));
    } else {
        snprintf(b, sizeof(b), "--");
    }
    row(187, "WON ON OUR SERVE", b);
}

void PadelApp::drawEffort()
{
    lv_obj_set_style_bg_color(mRoot, lv_color_hex(WHITE), 0);
    text(mRoot, 120, 28, "EFFORT", &poppins_14, DARK);
    char b[24];
    snprintf(b, sizeof(b), "%u", static_cast<unsigned>(mView.kcal));
    text(mRoot, 120, 66, b, &poppins_50, BLACK);
    text(mRoot, 120, 98, "kcal (estimate)", &poppins_14, DARK);
    text(mRoot, 120, 128, "STEPS", &poppins_14, DARK);
    snprintf(b, sizeof(b), "%u", static_cast<unsigned>(mView.steps));
    text(mRoot, 120, 150, b, &poppins_20, BLACK);
    text(mRoot, 74, 176, "AVG BPM", &poppins_14, DARK);
    snprintf(b, sizeof(b), mView.hrAvg ? "%u" : "--", static_cast<unsigned>(mView.hrAvg));
    text(mRoot, 74, 198, b, &poppins_20, BLACK);
    text(mRoot, 166, 176, "MAX BPM", &poppins_14, DARK);
    snprintf(b, sizeof(b), mView.hrMax ? "%u" : "--", static_cast<unsigned>(mView.hrMax));
    text(mRoot, 166, 198, b, &poppins_20, BLACK);
}
