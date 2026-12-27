#include <cassert>
#include <cstdio>
#include <cstring>
#include "Session.hpp"
using namespace Bloc;

int main()
{
    Session s;
    s.reset();
    assert(!s.undo() && s.tally().best() == -1 && s.tally().attempts() == 0);
    s.log(4, false); s.log(4, true); s.log(6, false);
    assert(s.tally().attempts() == 3 && s.tally().totalSends() == 1 && s.tally().best() == 4);
    s.log(6, true);
    assert(s.tally().best() == 6);
    assert(s.undo() && s.tally().best() == 4 && s.tally().fails[6] == 1);
    s.log(200, true);                       // out of range: ignored
    assert(s.tally().attempts() == 3);
    assert(std::strcmp(gradeName(Scale::FONT, 5), "6A+") == 0);
    assert(std::strcmp(gradeName(Scale::V, 15), "V15") == 0);

    s.reset();
    for (int i = 0; i < 300; ++i) s.log(1, true);
    assert(s.tally().sends[1] == 255);      // no overflow
    int n = 0; while (s.undo()) ++n;
    assert(n == Session::kUndoDepth);
    s.reset();
    s.log(4, true, 1, 30); s.log(5, false, 2, 45);
    assert(s.attempts() == 2 && s.climbSeconds() == 75 && s.attempt(1).boulder == 2);
    assert(s.undo() && s.climbSeconds() == 30 && s.attempts() == 1);
    std::puts("session tests: OK");
}
