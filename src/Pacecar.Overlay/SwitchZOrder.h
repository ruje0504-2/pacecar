// Switch overlay policy for composed fullscreen and borderless game windows.
#pragma once
namespace pacecar::overlay {
template<class Rect>
constexpr bool CoversDisplay(const Rect& game, const Rect& display) noexcept {
    return display.left < display.right && display.top < display.bottom &&
           game.left <= display.left && game.top <= display.top &&
           game.right >= display.right && game.bottom >= display.bottom;
}
template<class Window, class Previous>
bool ForegroundAbove(Window overlay, Window foreground, Previous previous) {
    if (!overlay || !foreground || overlay == foreground) return false;
    // Bound enumeration when another thread is changing the window list.
    for (unsigned i=0; i<256; ++i) {
        overlay=previous(overlay);
        if (!overlay) return false;
        if (overlay==foreground) return true;
    }
    return false;
}
}
