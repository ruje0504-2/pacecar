#pragma once

#include <cstdint>
#include <string_view>

namespace pacecar::overlay
{
constexpr bool IsDesktopSurface(bool shellWindow, std::wstring_view className) noexcept
{
    return shellWindow || className == L"Progman" || className == L"WorkerW" ||
           className == L"Shell_TrayWnd" || className == L"Shell_SecondaryTrayWnd";
}

// Keep the shell PID for API/GPU identification. Resolve the session compositor only
// on the desktop, and periodically refresh it in case DWM has restarted.
struct DesktopFrameTarget {
    std::uint32_t cached = 0;
    std::uint64_t refresh = 0;

    template<class Resolve>
    std::uint32_t Select(std::uint32_t foreground, bool desktop, bool enabled,
                         std::uint64_t now, Resolve resolve) noexcept
    {
        if (!enabled || !foreground) return 0;
        if (!desktop) return foreground;
        if (now >= refresh)
        {
            cached = resolve();
            refresh = now + (cached ? 5000 : 1000);
        }
        return cached;
    }
};
} // namespace pacecar::overlay
