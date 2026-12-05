// MatrixRain — заставка для Windows 11, Win32 + GDI, C++17.
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cstddef>
#include <cstdint>
#include <new>
#include "rain.hpp"
#include "resource.h"

namespace {
constexpr wchar_t windowClass[] = L"MatrixRain.Screen";
constexpr wchar_t settingsKey[] = L"Software\\MatrixRain";
constexpr UINT_PTR timerId = 1;
constexpr UINT frameMs = 33;

rain::Settings preferences;
rain::Atlas atlas;
POINT initialCursor{};
bool haveCursor = false;
bool running = false;
HINSTANCE appInstance{};

rain::Settings readSettings() {
    DWORD bits = 0, size = sizeof(bits);
    if (RegGetValueW(HKEY_CURRENT_USER, settingsKey, L"Preferences", RRF_RT_REG_DWORD,
                     nullptr, &bits, &size) == ERROR_SUCCESS &&
        (bits & 255) <= 2 && (bits >> 8) <= 2) {
        return {static_cast<int>(bits & 255), static_cast<int>(bits >> 8)};
    }
    return {};
}

bool saveSettings(rain::Settings value) {
    HKEY key{};
    if (RegCreateKeyExW(HKEY_CURRENT_USER, settingsKey, 0, nullptr, 0, KEY_SET_VALUE,
                        nullptr, &key, nullptr) != ERROR_SUCCESS) return false;
    DWORD bits = static_cast<DWORD>(value.speed | (value.density << 8));
    auto result = RegSetValueExW(key, L"Preferences", 0, REG_DWORD,
                                 reinterpret_cast<const BYTE*>(&bits), sizeof(bits));
    RegCloseKey(key);
    return result == ERROR_SUCCESS;
}

void fillCombo(HWND dialog, int id, const wchar_t* const (&items)[3], int selected) {
    for (auto item : items)
        SendDlgItemMessageW(dialog, id, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item));
    SendDlgItemMessageW(dialog, id, CB_SETCURSEL, static_cast<WPARAM>(selected), 0);
}

INT_PTR CALLBACK optionsProc(HWND dialog, UINT msg, WPARAM wp, LPARAM) {
    if (msg == WM_INITDIALOG) {
        const wchar_t* speeds[] = {L"Медленная", L"Обычная", L"Быстрая"};
        const wchar_t* densities[] = {L"Редкая", L"Средняя", L"Густая"};
        fillCombo(dialog, IDC_SPEED, speeds, preferences.speed);
        fillCombo(dialog, IDC_DENSITY, densities, preferences.density);
        return TRUE;
    }
    if (msg == WM_COMMAND && LOWORD(wp) == IDOK) {
        int speed = static_cast<int>(SendDlgItemMessageW(dialog, IDC_SPEED, CB_GETCURSEL, 0, 0));
        int density = static_cast<int>(SendDlgItemMessageW(dialog, IDC_DENSITY, CB_GETCURSEL, 0, 0));
        if (speed < 0 || speed > 2 || density < 0 || density > 2) return TRUE;
        if (!saveSettings({speed, density})) {
            MessageBoxW(dialog, L"Windows не удалось сохранить параметры.",
                        L"MatrixRain", MB_OK | MB_ICONWARNING);
            return TRUE;
        }
        EndDialog(dialog, IDOK);
        return TRUE;
    }
    if (msg == WM_CLOSE || (msg == WM_COMMAND && LOWORD(wp) == IDCANCEL)) {
        EndDialog(dialog, IDCANCEL);
        return TRUE;
    }
    return FALSE;
}

struct View {
    HWND hwnd{}, parent{};
    View* next{};
    rain::Scene scene{};
    rain::Pixel* pixels{};
    BITMAPINFO bitmap{};
    int clientW{}, clientH{};
    ULONGLONG lastTick{};

    ~View() { delete[] pixels; }

    bool resize(int width, int height) {
        clientW = width; clientH = height;
        if (width <= 0 || height <= 0) return true;
        int w, h;
        rain::canvasSize(width, height, w, h);
        if (pixels && w == scene.width && h == scene.height) return true;
        auto* replacement = new (std::nothrow) rain::Pixel[static_cast<std::size_t>(w) * h];
        if (!replacement) return false;
        delete[] pixels;
        pixels = replacement;
        auto seed = static_cast<std::uint32_t>(GetTickCount64()) ^
                    static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(hwnd) * 2654435761u);
        scene.reset(w, h, seed, preferences);
        bitmap.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bitmap.bmiHeader.biWidth = w;
        bitmap.bmiHeader.biHeight = -h;        // первая строка буфера находится сверху
        bitmap.bmiHeader.biPlanes = 1;
        bitmap.bmiHeader.biBitCount = 32;
        bitmap.bmiHeader.biCompression = BI_RGB;
        return true;
    }

    void paint(HDC dc) {
        if (!pixels || clientW <= 0 || clientH <= 0) return;
        scene.draw(pixels, atlas);
        bool shrinks = clientW < scene.width || clientH < scene.height;
        SetStretchBltMode(dc, shrinks ? HALFTONE : COLORONCOLOR);
        if (shrinks) SetBrushOrgEx(dc, 0, 0, nullptr);
        StretchDIBits(dc, 0, 0, clientW, clientH, 0, 0, scene.width, scene.height,
                      pixels, &bitmap, DIB_RGB_COLORS, SRCCOPY);
    }
};
View* views{};

bool cursorMoved() {
    POINT now{};
    if (!GetCursorPos(&now)) return false;
    if (!haveCursor) { initialCursor = now; haveCursor = true; }
    LONG dx = now.x - initialCursor.x, dy = now.y - initialCursor.y;
    return dx > 5 || dx < -5 || dy > 5 || dy < -5;
}

LRESULT CALLBACK screenProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        auto* create = reinterpret_cast<const CREATESTRUCTW*>(lp);
        auto* view = static_cast<View*>(create->lpCreateParams);
        view->hwnd = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(view));
    }
    auto* view = reinterpret_cast<View*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!view) return DefWindowProcW(hwnd, msg, wp, lp);

    switch (msg) {
    case WM_CREATE: {
        RECT area{};
        if (!GetClientRect(hwnd, &area) || !view->resize(area.right, area.bottom)) return -1;
        view->lastTick = GetTickCount64();
        return SetTimer(hwnd, timerId, frameMs, nullptr) ? 0 : -1;
    }
    case WM_SIZE: {
        RECT area{};
        if (GetClientRect(hwnd, &area) && !view->resize(area.right, area.bottom))
            PostQuitMessage(1);
        return 0;
    }
    case WM_TIMER: {
        if (wp != timerId) break;
        if (view->parent) {
            RECT area{};
            if (!IsWindow(view->parent) || !GetClientRect(view->parent, &area)) {
                PostQuitMessage(0);
                return 0;
            }
            if (area.right != view->clientW || area.bottom != view->clientH)
                SetWindowPos(hwnd, nullptr, 0, 0, area.right, area.bottom, SWP_NOZORDER | SWP_NOACTIVATE);
        } else if (cursorMoved()) {
            PostQuitMessage(0);
            return 0;
        }
        ULONGLONG now = GetTickCount64();
        ULONGLONG elapsed = now - view->lastTick;
        view->lastTick = now;
        if (view->pixels) {
            float dt = static_cast<float>(elapsed > 150 ? 150 : elapsed) / 1000.f;
            view->scene.advance(dt);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT paint{};
        HDC dc = BeginPaint(hwnd, &paint);
        view->paint(dc);
        EndPaint(hwnd, &paint);
        return 0;
    }
    case WM_SETCURSOR:
        if (!view->parent) { SetCursor(nullptr); return TRUE; }
        break;
    case WM_KEYDOWN: case WM_SYSKEYDOWN:
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN: case WM_XBUTTONDOWN:
    case WM_MOUSEWHEEL: case WM_MOUSEHWHEEL:
        if (!view->parent) { PostQuitMessage(0); return 0; }
        break;
    case WM_ACTIVATEAPP:
        if (running && !view->parent && !wp) PostQuitMessage(0);
        break;
    case WM_DISPLAYCHANGE:
        if (!view->parent) PostQuitMessage(0);
        break;
    case WM_CLOSE:
        PostQuitMessage(0);
        return 0;
    case WM_DESTROY:
        KillTimer(hwnd, timerId);
        if (running) PostQuitMessage(0);
        return 0;
    case WM_NCDESTROY:
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        view->hwnd = nullptr;
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

bool addView(HWND parent, const RECT& rect) {
    auto* view = new (std::nothrow) View{};
    if (!view) return false;
    view->parent = parent;
    HWND hwnd = CreateWindowExW(parent ? WS_EX_NOACTIVATE : (WS_EX_TOPMOST | WS_EX_TOOLWINDOW),
                                windowClass, L"MatrixRain", parent ? WS_CHILD : WS_POPUP,
                                rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top,
                                parent, nullptr, appInstance, view);
    if (!hwnd) { delete view; return false; }
    view->next = views;
    views = view;
    ShowWindow(hwnd, SW_SHOWNOACTIVATE);
    return true;
}

BOOL CALLBACK addMonitor(HMONITOR, HDC, LPRECT rect, LPARAM) {
    return addView(nullptr, *rect) ? TRUE : FALSE;
}

void removeViews() {
    running = false;
    while (views) {
        View* first = views;
        views = first->next;
        if (first->hwnd) DestroyWindow(first->hwnd);
        delete first;
    }
}

bool isSpace(wchar_t c) { return c == L' ' || c == L'\t'; }
struct Launch { wchar_t mode; HWND parent; };

Launch commandLine(const wchar_t* args) {
    while (isSpace(*args)) ++args;
    if (!*args) return {L'c', nullptr};
    if (*args != L'/' && *args != L'-') return {};
    ++args;
    wchar_t mode = *args++;
    if (mode >= L'A' && mode <= L'Z') mode += L'a' - L'A';
    if (mode != L'p' && mode != L's' && mode != L'c') return {};
    if (*args && !isSpace(*args) && *args != L':') return {};
    while (*args == L':' || isSpace(*args)) ++args;
    if (!*args) return {mode, nullptr};
    bool quoted = *args == L'"';
    if (quoted) ++args;
    unsigned base = 10;
    if (args[0] == L'0' && (args[1] == L'x' || args[1] == L'X')) { base = 16; args += 2; }
    std::uintptr_t n = 0;
    bool any = false;
    for (; *args; ++args) {
        unsigned digit;
        if (*args >= L'0' && *args <= L'9') digit = *args - L'0';
        else if (*args >= L'a' && *args <= L'f') digit = *args - L'a' + 10;
        else if (*args >= L'A' && *args <= L'F') digit = *args - L'A' + 10;
        else break;
        if (digit >= base || n > (UINTPTR_MAX - digit) / base) return {};
        n = n * base + digit;
        any = true;
    }
    if (quoted && *args++ != L'"') return {};
    while (isSpace(*args)) ++args;
    if (!any || *args) return {};
    return {mode, reinterpret_cast<HWND>(n)};
}
} // namespace

extern "C" int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR args, int) {
    appInstance = instance;
    Launch launch = commandLine(args);
    if (!launch.mode || (launch.mode == L'p' && !IsWindow(launch.parent))) return 1;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (launch.mode == L'p') SetThreadDpiAwarenessContext(GetWindowDpiAwarenessContext(launch.parent));
    preferences = readSettings();

    if (launch.mode == L'c') {
        HWND owner = IsWindow(launch.parent) ? launch.parent : GetForegroundWindow();
        return DialogBoxParamW(instance, MAKEINTRESOURCEW(IDD_OPTIONS), owner, optionsProc, 0) == -1 ? 1 : 0;
    }
    atlas.build();
    WNDCLASSW wc{};
    wc.lpfnWndProc = screenProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    wc.lpszClassName = windowClass;
    if (!RegisterClassW(&wc)) return 1;

    bool ready;
    if (launch.mode == L'p') {
        RECT bounds{};
        ready = GetClientRect(launch.parent, &bounds) && addView(launch.parent, bounds);
    } else {
        haveCursor = GetCursorPos(&initialCursor) != FALSE;
        ready = EnumDisplayMonitors(nullptr, nullptr, addMonitor, 0) != FALSE && views;
        if (ready) {
            SetForegroundWindow(views->hwnd);
            SetFocus(views->hwnd);
            SetCursor(nullptr);
        }
    }
    int code = 1;
    if (ready) {
        running = true;
        MSG msg{};
        BOOL status;
        while ((status = GetMessageW(&msg, nullptr, 0, 0)) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (status == 0) code = static_cast<int>(msg.wParam);
    }
    removeViews();
    return code;
}
