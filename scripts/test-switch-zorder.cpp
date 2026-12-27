#include "../src/Pacecar.Overlay/SwitchZOrder.h"
#include <cassert>
struct R {int left,top,right,bottom;};
int main() {
    using namespace pacecar::overlay;
    constexpr R display{0,0,1280,720};
    static_assert(CoversDisplay(display,display));
    static_assert(CoversDisplay(R{-8,-8,1288,728},display));
    static_assert(!CoversDisplay(R{0,0,1280,680},display));
    static_assert(!CoversDisplay(R{0,0,640,360},display));
    static_assert(!CoversDisplay(R{-1280,0,0,720},display));
    static_assert(!CoversDisplay(display,R{}));
    auto previous=[](int h){return h-1;};
    assert(ForegroundAbove(4,2,previous));
    assert(!ForegroundAbove(2,4,previous));
    assert(!ForegroundAbove(2,2,previous));
    assert(!ForegroundAbove(2,0,previous));
    int n=0;
    assert(!ForegroundAbove(2,7,[&](int h){n++;return h;}));
    assert(n==256);
}
