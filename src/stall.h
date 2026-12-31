// The pause menu stops every script, and ViceHook goes on showing the last frame it was given: the speedometer would stay
// over the pause menu. So each frame notes what was drawn where, and when no frame came for a moment a thread of its own
// cuts those places out of ViceHook's overlay window, until the frames come again. Other plugins' drawings stay as they are.
// (After Kerosene's drivetrain_visibility.cpp, MIT, which does it for its own panel.)
#pragma once
#include <windows.h>

#include <atomic>
#include <mutex>
#include <vector>

namespace stall {
struct Place { float x, y, w, h; };  // in parts of the window
inline std::vector<Place> building, drawn;
inline std::mutex lock;
inline std::atomic<ULONGLONG> at{0};
inline std::atomic<bool> stop{false};
inline HANDLE thread = nullptr;
constexpr ULONGLONG kAfter = 200;

inline void note(float x, float y, float w, float h) { if (w > 0 && h > 0) building.push_back({x, y, w, h}); }
inline void frame() {  // script thread, after everything is drawn
    {
        std::lock_guard<std::mutex> l(lock);
        drawn.swap(building);
    }
    building.clear();
    at = GetTickCount64();
}
inline bool overlay(HWND w) {
    DWORD pid = 0;
    wchar_t name[40] = {};
    return w && GetWindowThreadProcessId(w, &pid) && pid == GetCurrentProcessId() && GetClassNameW(w, name, 40) && !wcscmp(name, L"ViceHookOverlay");
}
inline HWND find() {
    for (HWND w = nullptr; (w = FindWindowExW(nullptr, w, L"ViceHookOverlay", nullptr));) if (overlay(w) && IsWindowVisible(w)) return w;
    return nullptr;
}
struct Cut {
    HWND window = nullptr;
    HRGN mine = nullptr;  // a copy of what was set
    bool make(HWND w, const std::vector<Place>& places) {
        RECT r{};
        if (places.empty() || !GetClientRect(w, &r) || r.right < 64 || r.bottom < 64) return false;
        HRGN had = CreateRectRgn(0, 0, 0, 0), whole = CreateRectRgn(0, 0, r.right, r.bottom);
        bool ok = GetWindowRgn(w, had) == ERROR;  // it has none: another's stays untouched
        for (const Place& p : places) {
            if (!ok) break;
            HRGN hole = CreateRectRgn(int(p.x * r.right) - 3, int(p.y * r.bottom) - 3, int((p.x + p.w) * r.right) + 4, int((p.y + p.h) * r.bottom) + 4);
            CombineRgn(whole, whole, hole, RGN_DIFF);
            DeleteObject(hole);
        }
        if (ok) CombineRgn(had, whole, nullptr, RGN_COPY);
        if (ok && SetWindowRgn(w, whole, TRUE)) return window = w, mine = had, true;  // Windows owns WHOLE now
        DeleteObject(whole), DeleteObject(had);
        return false;
    }
    void undo() {
        if (!mine) return;
        HRGN now = CreateRectRgn(0, 0, 0, 0);
        if (overlay(window) && GetWindowRgn(window, now) != ERROR && EqualRgn(now, mine)) SetWindowRgn(window, nullptr, TRUE);
        DeleteObject(now), DeleteObject(mine);
        mine = nullptr, window = nullptr;
    }
};
inline DWORD WINAPI watch(void*) {
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    Cut cut;
    ULONGLONG tried = 0;
    while (!stop) {
        const ULONGLONG last = at, now = GetTickCount64();
        if (cut.mine && last != tried) cut.undo();
        if (last && last != tried && now > last && now - last >= kAfter) {
            std::vector<Place> places;
            {
                std::lock_guard<std::mutex> l(lock);
                places = drawn;
            }
            if (const HWND w = places.empty() ? nullptr : find(); w && at == last) cut.make(w, places), tried = last;
        }
        Sleep(cut.mine ? 10 : 40);
    }
    cut.undo();
    return 0;
}
inline void start() { stop = false, thread = CreateThread(nullptr, 0, watch, nullptr, 0, nullptr); }
inline void end() {
    stop = true;
    if (thread) WaitForSingleObject(thread, 2000), CloseHandle(thread), thread = nullptr;
}
}  // namespace stall
