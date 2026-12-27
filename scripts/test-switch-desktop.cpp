#include "../src/Pacecar.Overlay/SwitchDesktop.h"
#include <cassert>

int main()
{
    using namespace pacecar::overlay;
    static_assert(IsDesktopSurface(true, L""));
    static_assert(IsDesktopSurface(false, L"Progman"));
    static_assert(IsDesktopSurface(false, L"WorkerW"));
    static_assert(IsDesktopSurface(false, L"Shell_TrayWnd"));
    static_assert(IsDesktopSurface(false, L"Shell_SecondaryTrayWnd"));
    static_assert(!IsDesktopSurface(false, L"CabinetWClass"));
    DesktopFrameTarget target;
    unsigned count = 0, pid = 1204;
    auto lookup = [&] { ++count; return pid; };
    assert(target.Select(5460, true, false, 1, lookup) == 0);
    assert(target.Select(0, true, true, 1, lookup) == 0);
    assert(target.Select(8148, false, true, 2, lookup) == 8148 && count == 0);
    assert(target.Select(5460, true, true, 3, lookup) == 1204 && count == 1);
    assert(target.Select(5460, true, true, 4000, lookup) == 1204 && count == 1);
    assert(target.Select(5460, false, true, 4001, lookup) == 5460);
    assert(target.Select(6556, false, true, 4002, lookup) == 6556);
    pid = 0;
    assert(target.Select(5460, true, true, 5003, lookup) == 0 && count == 2);
    pid = 3332;
    assert(target.Select(5460, true, true, 6003, lookup) == 3332 && count == 3);
    assert(target.Select(5460, true, false, 6004, lookup) == 0);
}
