// A bouldering session. Pure logic: no SDK, no heap, testable on a PC.
#ifndef BLOC_SESSION_HPP
#define BLOC_SESSION_HPP

#include <cstdint>

namespace Bloc {

constexpr uint8_t kGrades = 16;
enum class Scale : uint8_t { FONT, V };

inline const char* gradeName(Scale scale, uint8_t grade)
{
    static const char* const font[kGrades] = {"4", "5A", "5B", "5C", "6A", "6A+", "6B", "6B+",
                                              "6C", "6C+", "7A", "7A+", "7B", "7B+", "7C", "8A"};
    static const char* const v[kGrades] = {"V0", "V1", "V2", "V3", "V4", "V5", "V6", "V7",
                                           "V8", "V9", "V10", "V11", "V12", "V13", "V14", "V15"};
    return (scale == Scale::V ? v : font)[grade < kGrades ? grade : kGrades - 1];
}

struct Tally {
    uint8_t sends[kGrades] = {};
    uint8_t fails[kGrades] = {};

    uint16_t totalSends() const
    {
        uint16_t n = 0;
        for (uint8_t g = 0; g < kGrades; ++g) { n = static_cast<uint16_t>(n + sends[g]); }
        return n;
    }
    uint16_t attempts() const
    {
        uint16_t n = totalSends();
        for (uint8_t g = 0; g < kGrades; ++g) { n = static_cast<uint16_t>(n + fails[g]); }
        return n;
    }
    // Hardest grade sent, or -1.
    int best() const
    {
        for (int g = kGrades - 1; g >= 0; --g) {
            if (sends[g]) { return g; }
        }
        return -1;
    }
};

struct Attempt {
    uint8_t  grade   = 0;
    uint8_t  sent    = 0;
    uint8_t  boulder = 0;
    uint16_t seconds = 0;
};

class Session {
public:
    static constexpr uint8_t kUndoDepth = 100;   // also the length of the history

    void reset()
    {
        mTally  = Tally{};
        mCount    = 0;
        mClimbSec = 0;
    }

    void log(uint8_t grade, bool sent, uint8_t boulder = 0, uint16_t seconds = 0)
    {
        if (grade >= kGrades) { return; }
        uint8_t& n = sent ? mTally.sends[grade] : mTally.fails[grade];
        if (n == 255) { return; }
        ++n;
        if (mCount == kUndoDepth) {              // full: forget the oldest
            for (uint8_t i = 1; i < kUndoDepth; ++i) { mLog[i - 1] = mLog[i]; }
            --mCount;
        }
        mLog[mCount++] = {grade, static_cast<uint8_t>(sent ? 1 : 0), boulder, seconds};
        mClimbSec += seconds;
    }

    // Removes the last attempt.
    bool undo()
    {
        if (mCount == 0) { return false; }
        const Attempt& a = mLog[--mCount];
        mClimbSec -= a.seconds;
        --(a.sent ? mTally.sends[a.grade] : mTally.fails[a.grade]);
        return true;
    }

    const Tally& tally() const { return mTally; }
    uint8_t attempts() const { return mCount; }
    const Attempt& attempt(uint8_t i) const { return mLog[i]; }
    uint32_t climbSeconds() const { return mClimbSec; }

private:
    Tally   mTally{};
    Attempt  mLog[kUndoDepth] = {};
    uint8_t  mCount    = 0;
    uint32_t mClimbSec = 0;
};

}  // namespace Bloc

#endif  // BLOC_SESSION_HPP
