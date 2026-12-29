#include <cassert>
#include <cstdio>
#include "PadelScore.hpp"
using namespace Padel;

static void game(Match& m, Team t) { for (int i = 0; i < 4; ++i) m.point(t); }

int main()
{
    Match m;
    m.start(GOLDEN, US);
    assert(m.state().serveFromRight());
    m.point(US);
    assert(!m.state().serveFromRight());

    // Golden point: 40-40 then the next point wins the game.
    m.start(GOLDEN, US);
    for (int i = 0; i < 3; ++i) { m.point(US); m.point(THEM); }
    assert(m.state().event == GOLDEN_POINT);
    m.point(THEM);
    assert(m.state().games[THEM] == 1 && m.state().server == THEM && m.state().event == CHANGE_SIDES);
    assert(m.state().lastWinner == THEM);

    // Advantage: needs two in a row, and returns to deuce.
    m.start(ADVANTAGE, US);
    for (int i = 0; i < 3; ++i) { m.point(US); m.point(THEM); }
    m.point(US);   assert(m.state().points[US] == 4);
    m.point(THEM); assert(m.state().points[US] == 3 && m.state().points[THEM] == 3);
    m.point(US); m.point(US); assert(m.state().games[US] == 1);

    // Star Point: two advantages, then the next point decides.
    m.start(STAR, US);
    for (int i = 0; i < 3; ++i) { m.point(US); m.point(THEM); }
    assert(!m.state().isGoldenPoint(STAR) && m.state().event != GOLDEN_POINT);
    m.point(US);   m.point(THEM);
    assert(!m.state().isGoldenPoint(STAR));
    m.point(THEM); m.point(US);
    assert(m.state().isGoldenPoint(STAR) && m.state().event == GOLDEN_POINT);
    assert(m.undo() && !m.state().isGoldenPoint(STAR));
    m.point(US);   m.point(US);
    assert(m.state().games[US] == 1);
    for (int i = 0; i < 3; ++i) { m.point(US); m.point(THEM); }   // new game, count restarts
    assert(!m.state().isGoldenPoint(STAR));

    // Set at 6-4.
    m.start(GOLDEN, US);
    for (int i = 0; i < 4; ++i) { game(m, US); game(m, THEM); }
    game(m, US); game(m, US);
    assert(m.state().sets[US] == 1 && m.state().history[0][US] == 6 && m.state().history[0][THEM] == 4);

    // Tie-break: serve rotation, side changes, and who serves afterwards.
    m.start(GOLDEN, US);
    for (int i = 0; i < 5; ++i) { game(m, US); game(m, THEM); }
    game(m, US); game(m, THEM);
    assert(m.state().tieBreak && m.state().server == US);
    m.point(US);   assert(m.state().server == THEM);
    m.point(US);   assert(m.state().server == THEM);
    m.point(US);   assert(m.state().server == US);
    m.point(THEM); m.point(THEM); m.point(THEM);
    assert(m.state().event == CHANGE_SIDES);
    for (int i = 0; i < 4; ++i) m.point(US);
    assert(m.state().sets[US] == 1 && m.state().history[0][US] == 7 && m.state().history[0][THEM] == 6);
    assert(m.state().server == THEM && !m.state().tieBreak);

    // Match over after two sets; undo reopens it; no points accepted when over.
    m.start(GOLDEN, US);
    for (int i = 0; i < 12; ++i) game(m, US);
    assert(m.state().over && m.state().sets[US] == 2);
    m.point(THEM); assert(m.state().points[THEM] == 0);
    assert(m.undo() && !m.state().over && m.state().points[US] == 3);

    // Undo history is bounded and safe.
    m.start(GOLDEN, US);
    assert(!m.undo());
    for (int i = 0; i < 100; ++i) m.point(i % 2 ? US : THEM);
    int n = 0; while (m.undo()) ++n;
    assert(n == Match::kUndoDepth);

    std::puts("score tests: OK");
}
