// Padel scoring rules. Pure logic: no SDK, no heap, testable on a PC.
#ifndef PADEL_SCORE_HPP
#define PADEL_SCORE_HPP

#include <cstdint>

namespace Padel {

enum Team : uint8_t { US = 0, THEM = 1 };

// What happens at deuce. The values are the ones saved in the settings file.
// Star Point (FIP 2026): at most two advantages, then one deciding point.
enum Rule : uint8_t { ADVANTAGE = 0, GOLDEN = 1, STAR = 2 };

// What the last point triggered, for full-screen alerts.
enum Event : uint8_t { NONE = 0, GOLDEN_POINT = 1, CHANGE_SIDES = 2, GAME_WON = 3 };

struct State {
    uint8_t points[2]   = {0, 0};   // raw points in the game or tie-break
    uint8_t games[2]    = {0, 0};   // games in the current set
    uint8_t sets[2]     = {0, 0};
    uint8_t history[3][2] = {};     // games of each finished set
    uint8_t server      = US;
    uint8_t tbFirst     = US;       // who served first in the tie-break
    uint8_t tieBreak    = 0;
    uint8_t over        = 0;
    uint8_t event       = NONE;
    uint8_t advLost     = 0;        // advantages lost in this game
    uint8_t lastWinner  = US;       // team that won the last game

    // Match statistics: part of the state, so undo takes them back too.
    uint16_t won[2]      = {0, 0};   // points
    uint16_t serveWon    = 0;        // points we won on our serve
    uint16_t servePlayed = 0;
    uint8_t  streak[2]   = {0, 0};   // points in a row, now and best
    uint8_t  best[2]     = {0, 0};
    uint8_t  totalGames[2]   = {0, 0};   // games won over the whole match

    uint8_t setsPlayed() const { return static_cast<uint8_t>(sets[0] + sets[1]); }
    // Serve from the right after an even number of points, from the left after odd.
    bool serveFromRight() const { return ((points[0] + points[1]) % 2) == 0; }
    // True when the next point decides the game.
    bool isGoldenPoint(uint8_t rule) const
    {
        return !tieBreak && points[0] == 3 && points[1] == 3
            && (rule == GOLDEN || (rule == STAR && advLost >= 2));
    }
};

class Match {
public:
    static constexpr uint8_t kUndoDepth = 64;

    void start(Rule rule, Team firstServer)
    {
        mState        = State{};
        mState.server = firstServer;
        mRule         = rule;
        mCount        = 0;
        mHead         = 0;
    }

    const State& state() const { return mState; }
    Rule rule() const { return mRule; }

    void point(Team team)
    {
        if (mState.over) {
            return;
        }
        push();
        mState.event = NONE;
        const bool deciding = mState.isGoldenPoint(mRule);
        const Team other = team == US ? THEM : US;
        uint8_t& mine    = mState.points[team];
        uint8_t& theirs  = mState.points[other];
        ++mine;
        ++mState.won[team];
        if (mState.server == US) {
            ++mState.servePlayed;
            if (team == US) { ++mState.serveWon; }
        }
        mState.streak[other] = 0;
        if (mState.streak[team] < 255) { ++mState.streak[team]; }
        if (mState.streak[team] > mState.best[team]) { mState.best[team] = mState.streak[team]; }

        if (mState.tieBreak) {
            if (mine >= 7 && mine - theirs >= 2) {
                winGame(team);
                return;
            }
            const uint8_t played = static_cast<uint8_t>(mine + theirs);
            if (played % 2 == 1) {
                mState.server = flip(mState.server);
            }
            if (played % 6 == 0) {
                mState.event = CHANGE_SIDES;
            }
            return;
        }

        const bool won = mine >= 4 && (mine - theirs >= 2 || deciding);
        if (won) {
            winGame(team);
            return;
        }
        // Advantage lost: back to deuce, keeps the counters bounded.
        if (mine == 4 && theirs == 4) {
            mine = theirs = 3;
            if (mState.advLost < 255) { ++mState.advLost; }
        }
        if (mState.isGoldenPoint(mRule)) {
            mState.event = GOLDEN_POINT;
        }
    }

    bool undo()
    {
        if (mCount == 0) {
            return false;
        }
        mHead        = static_cast<uint8_t>((mHead + kUndoDepth - 1) % kUndoDepth);
        mState       = mUndo[mHead];
        mState.event = NONE;
        --mCount;
        return true;
    }

private:
    static uint8_t flip(uint8_t team) { return team == US ? THEM : US; }

    void push()
    {
        mUndo[mHead] = mState;
        mHead        = static_cast<uint8_t>((mHead + 1) % kUndoDepth);
        if (mCount < kUndoDepth) {
            ++mCount;
        }
    }

    void winGame(Team team)
    {
        const Team other        = team == US ? THEM : US;
        const bool wasTieBreak  = mState.tieBreak != 0;
        mState.points[0] = mState.points[1] = 0;
        mState.advLost = 0;
        ++mState.games[team];
        ++mState.totalGames[team];
        mState.lastWinner = team;
        // After a tie-break the team that received first serves.
        mState.server = flip(wasTieBreak ? mState.tbFirst : mState.server);

        const uint8_t g = mState.games[team];
        const uint8_t o = mState.games[other];
        const bool odd  = ((g + o) % 2) == 1;

        if (wasTieBreak || (g >= 6 && g - o >= 2)) {
            const uint8_t set      = mState.setsPlayed();
            mState.history[set][0] = mState.games[0];
            mState.history[set][1] = mState.games[1];
            ++mState.sets[team];
            mState.games[0] = mState.games[1] = 0;
            mState.tieBreak = 0;
            if (mState.sets[team] == 2) {
                mState.over = 1;
                return;
            }
        } else if (g == 6 && o == 6) {
            mState.tieBreak = 1;
            mState.tbFirst  = mState.server;
        }
        mState.event = odd ? CHANGE_SIDES : GAME_WON;
    }

    State   mState{};
    State   mUndo[kUndoDepth]{};
    uint8_t mHead   = 0;
    uint8_t mCount  = 0;
    Rule    mRule   = GOLDEN;
};

}  // namespace Padel

#endif  // PADEL_SCORE_HPP
