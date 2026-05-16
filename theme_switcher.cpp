#ifndef UNICODE
#define UNICODE
#endif

#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>
#include <dwmapi.h>
#include <shellapi.h>

#include <string>

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif

#ifndef DWMWA_BORDER_COLOR
#define DWMWA_BORDER_COLOR 34
#endif

#ifndef DWMWA_CAPTION_COLOR
#define DWMWA_CAPTION_COLOR 35
#endif

#ifndef DWMWA_TEXT_COLOR
#define DWMWA_TEXT_COLOR 36
#endif

#ifndef DWMWA_COLOR_DEFAULT
#define DWMWA_COLOR_DEFAULT 0xFFFFFFFF
#endif

namespace {

constexpr wchar_t kAppName[] = L"ThemeSwitcher";
constexpr wchar_t kVersion[] = L"1.0.0";
constexpr wchar_t kAuthor[] = L"lhb";
constexpr wchar_t kRegistryPath[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
constexpr wchar_t kAppsUseLightTheme[] = L"AppsUseLightTheme";
constexpr UINT kTrayMessage = WM_APP + 1;
constexpr UINT kTrayId = 100;

constexpr int IDC_STATUS = 1001;
constexpr int IDC_TOGGLE = 1002;
constexpr int IDC_ABOUT = 1003;
constexpr int IDC_LIGHT = 1004;
constexpr int IDC_DARK = 1005;
constexpr int IDC_EXIT = 1006;
constexpr int IDM_SHOW = 2001;
constexpr int IDM_LIGHT = 2002;
constexpr int IDM_DARK = 2003;
constexpr int IDM_EXIT = 2004;
constexpr int TIMER_CLEAR_HINT = 3001;
constexpr int TIMER_THEME_ANIMATION = 3002;
constexpr int kAnimationFrames = 10;

HINSTANCE g_instance = nullptr;
HWND g_window = nullptr;
HWND g_subtitle = nullptr;
HWND g_status_label = nullptr;
HWND g_toggle = nullptr;
HWND g_about = nullptr;
HWND g_exit = nullptr;
NOTIFYICONDATAW g_tray{};
bool g_is_light = true;
std::wstring g_status_text;
int g_animation_frame = kAnimationFrames;
COLORREF g_anim_from_bg = RGB(255, 255, 255);
COLORREF g_anim_to_bg = RGB(255, 255, 255);
COLORREF g_anim_from_text = RGB(0, 0, 0);
COLORREF g_anim_to_text = RGB(0, 0, 0);
COLORREF g_anim_from_button = RGB(240, 240, 240);
COLORREF g_anim_to_button = RGB(240, 240, 240);
COLORREF g_anim_from_button_text = RGB(0, 0, 0);
COLORREF g_anim_to_button_text = RGB(0, 0, 0);
HBRUSH g_window_brush = nullptr;

HFONT SystemMessageFont();
void SetControlFont(HWND hwnd, HFONT font);

COLORREF LightBackground() {
    return GetSysColor(COLOR_WINDOW);
}

COLORREF LightText() {
    return GetSysColor(COLOR_WINDOWTEXT);
}

COLORREF DarkBackground() {
    return RGB(32, 32, 32);
}

COLORREF DarkText() {
    return RGB(245, 245, 245);
}

COLORREF LightButton() {
    return GetSysColor(COLOR_BTNFACE);
}

COLORREF LightButtonText() {
    return GetSysColor(COLOR_BTNTEXT);
}

COLORREF DarkButton() {
    return RGB(45, 45, 45);
}

COLORREF DarkButtonText() {
    return RGB(245, 245, 245);
}

int MixChannel(int from, int to, int frame) {
    return from + ((to - from) * frame) / kAnimationFrames;
}

COLORREF MixColor(COLORREF from, COLORREF to, int frame) {
    return RGB(
        MixChannel(GetRValue(from), GetRValue(to), frame),
        MixChannel(GetGValue(from), GetGValue(to), frame),
        MixChannel(GetBValue(from), GetBValue(to), frame));
}

COLORREF CurrentBackground() {
    return MixColor(g_anim_from_bg, g_anim_to_bg, g_animation_frame);
}

COLORREF CurrentTextColor() {
    return MixColor(g_anim_from_text, g_anim_to_text, g_animation_frame);
}

COLORREF CurrentButtonColor() {
    return MixColor(g_anim_from_button, g_anim_to_button, g_animation_frame);
}

COLORREF CurrentButtonTextColor() {
    return MixColor(g_anim_from_button_text, g_anim_to_button_text, g_animation_frame);
}

void SetWindowBrush(COLORREF color) {
    if (g_window_brush) {
        DeleteObject(g_window_brush);
    }
    g_window_brush = CreateSolidBrush(color);
}

void ApplyWindowFrameTheme(HWND hwnd, bool is_light) {
    BOOL dark = is_light ? FALSE : TRUE;
    DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));

    COLORREF caption = is_light ? DWMWA_COLOR_DEFAULT : RGB(32, 32, 32);
    COLORREF text = is_light ? DWMWA_COLOR_DEFAULT : RGB(245, 245, 245);
    COLORREF border = is_light ? DWMWA_COLOR_DEFAULT : RGB(32, 32, 32);
    DwmSetWindowAttribute(hwnd, DWMWA_CAPTION_COLOR, &caption, sizeof(caption));
    DwmSetWindowAttribute(hwnd, DWMWA_TEXT_COLOR, &text, sizeof(text));
    DwmSetWindowAttribute(hwnd, DWMWA_BORDER_COLOR, &border, sizeof(border));
}

void InvalidateChrome() {
    InvalidateRect(g_window, nullptr, FALSE);
    InvalidateRect(g_toggle, nullptr, FALSE);
    InvalidateRect(g_about, nullptr, FALSE);
    InvalidateRect(g_exit, nullptr, FALSE);
}

std::wstring LastErrorText(DWORD error) {
    wchar_t* buffer = nullptr;
    DWORD length = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr,
        error,
        0,
        reinterpret_cast<LPWSTR>(&buffer),
        0,
        nullptr);

    std::wstring text = length && buffer ? buffer : L"Unknown error";
    if (buffer) {
        LocalFree(buffer);
    }
    return text;
}

bool ReadAppMode(bool& is_light) {
    HKEY key = nullptr;
    DWORD value = 1;
    DWORD value_size = sizeof(value);

    LSTATUS status = RegOpenKeyExW(HKEY_CURRENT_USER, kRegistryPath, 0, KEY_QUERY_VALUE, &key);
    if (status != ERROR_SUCCESS) {
        is_light = true;
        return false;
    }

    status = RegQueryValueExW(
        key,
        kAppsUseLightTheme,
        nullptr,
        nullptr,
        reinterpret_cast<LPBYTE>(&value),
        &value_size);
    RegCloseKey(key);

    if (status != ERROR_SUCCESS) {
        is_light = true;
        return false;
    }

    is_light = value != 0;
    return true;
}

void BroadcastThemeChanged() {
    DWORD_PTR result = 0;
    const wchar_t* areas[] = {
        L"ImmersiveColorSet",
        L"WindowsThemeElement",
        L"Personalize",
    };

    for (const wchar_t* area : areas) {
        SendMessageTimeoutW(
            HWND_BROADCAST,
            WM_SETTINGCHANGE,
            0,
            reinterpret_cast<LPARAM>(area),
            SMTO_ABORTIFHUNG | SMTO_NOTIMEOUTIFNOTHUNG,
            100,
            &result);
    }
}

DWORD WINAPI BroadcastThreadProc(LPVOID) {
    BroadcastThemeChanged();
    return 0;
}

void BroadcastThemeChangedAsync() {
    HANDLE thread = CreateThread(nullptr, 0, BroadcastThreadProc, nullptr, 0, nullptr);
    if (thread) {
        CloseHandle(thread);
    }
}

bool WriteAppMode(bool is_light, std::wstring* error_text = nullptr) {
    HKEY key = nullptr;
    DWORD disposition = 0;
    LSTATUS status = RegCreateKeyExW(
        HKEY_CURRENT_USER,
        kRegistryPath,
        0,
        nullptr,
        REG_OPTION_NON_VOLATILE,
        KEY_SET_VALUE,
        nullptr,
        &key,
        &disposition);

    if (status != ERROR_SUCCESS) {
        if (error_text) {
            *error_text = LastErrorText(status);
        }
        return false;
    }

    DWORD value = is_light ? 1 : 0;
    status = RegSetValueExW(
        key,
        kAppsUseLightTheme,
        0,
        REG_DWORD,
        reinterpret_cast<const BYTE*>(&value),
        sizeof(value));
    RegCloseKey(key);

    if (status != ERROR_SUCCESS) {
        if (error_text) {
            *error_text = LastErrorText(status);
        }
        return false;
    }

    return true;
}

HFONT SystemMessageFont() {
    NONCLIENTMETRICSW metrics{};
    metrics.cbSize = sizeof(metrics);
    if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0)) {
        return CreateFontIndirectW(&metrics.lfMessageFont);
    }
    return static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
}

void SetControlFont(HWND hwnd, HFONT font) {
    SendMessageW(hwnd, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
}

void CenterWindow(HWND hwnd, int width, int height) {
    RECT work_area{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work_area, 0);
    int x = work_area.left + ((work_area.right - work_area.left) - width) / 2;
    int y = work_area.top + ((work_area.bottom - work_area.top) - height) / 2;
    SetWindowPos(hwnd, nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
}

void UpdateDisplay(const wchar_t* hint = nullptr, bool reread = true) {
    if (reread) {
        ReadAppMode(g_is_light);
    }

    g_status_text = hint ? hint : (g_is_light ? L"Light" : L"Dark");
    SetWindowTextW(g_toggle, g_is_light ? L"Switch to dark" : L"Switch to light");
    InvalidateChrome();

    if (g_tray.cbSize) {
        lstrcpynW(g_tray.szTip, g_is_light ? L"Current: Light mode" : L"Current: Dark mode", ARRAYSIZE(g_tray.szTip));
        Shell_NotifyIconW(NIM_MODIFY, &g_tray);
    }
}

HICON CreateTrayIcon(bool light_icon) {
    HDC screen = GetDC(nullptr);
    HDC mem = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, 32, 32);
    HBITMAP old_bitmap = static_cast<HBITMAP>(SelectObject(mem, bitmap));

    HBRUSH background = CreateSolidBrush(light_icon ? RGB(255, 255, 255) : RGB(32, 32, 32));
    RECT rect{0, 0, 32, 32};
    FillRect(mem, &rect, background);
    DeleteObject(background);

    HPEN border = CreatePen(PS_SOLID, 2, RGB(0, 120, 212));
    HPEN old_pen = static_cast<HPEN>(SelectObject(mem, border));
    HBRUSH old_brush = static_cast<HBRUSH>(SelectObject(mem, GetStockObject(NULL_BRUSH)));
    Ellipse(mem, 5, 5, 27, 27);

    HBRUSH accent = CreateSolidBrush(RGB(0, 120, 212));
    SelectObject(mem, accent);
    Pie(mem, 5, 5, 27, 27, 16, 5, 16, 27);

    SelectObject(mem, old_brush);
    SelectObject(mem, old_pen);
    DeleteObject(accent);
    DeleteObject(border);

    HBITMAP mask = CreateBitmap(32, 32, 1, 1, nullptr);
    ICONINFO info{};
    info.fIcon = TRUE;
    info.hbmColor = bitmap;
    info.hbmMask = mask;
    HICON icon = CreateIconIndirect(&info);

    SelectObject(mem, old_bitmap);
    DeleteObject(mask);
    DeleteObject(bitmap);
    DeleteDC(mem);
    ReleaseDC(nullptr, screen);

    return icon;
}

void RefreshTrayIcon() {
    if (!g_tray.cbSize) {
        return;
    }

    HICON old_icon = g_tray.hIcon;
    g_tray.hIcon = CreateTrayIcon(g_is_light);
    g_tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    lstrcpynW(g_tray.szTip, g_is_light ? L"Current: Light mode" : L"Current: Dark mode", ARRAYSIZE(g_tray.szTip));
    Shell_NotifyIconW(NIM_MODIFY, &g_tray);
    if (old_icon) {
        DestroyIcon(old_icon);
    }
}

void AddTrayIcon(HWND hwnd) {
    g_tray = {};
    g_tray.cbSize = sizeof(g_tray);
    g_tray.hWnd = hwnd;
    g_tray.uID = kTrayId;
    g_tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    g_tray.uCallbackMessage = kTrayMessage;
    g_tray.hIcon = CreateTrayIcon(g_is_light);
    lstrcpynW(g_tray.szTip, L"Theme Switcher", ARRAYSIZE(g_tray.szTip));
    Shell_NotifyIconW(NIM_ADD, &g_tray);
}

void RemoveTrayIcon() {
    if (g_tray.cbSize) {
        Shell_NotifyIconW(NIM_DELETE, &g_tray);
        if (g_tray.hIcon) {
            DestroyIcon(g_tray.hIcon);
        }
        g_tray = {};
    }
}

void SetModeAndRefresh(bool is_light) {
    if (is_light == g_is_light) {
        UpdateDisplay(g_is_light ? L"Light" : L"Dark", false);
        return;
    }

    std::wstring error;
    if (!WriteAppMode(is_light, &error)) {
        std::wstring message = L"Theme switch failed:\n" + error;
        MessageBoxW(g_window, message.c_str(), kAppName, MB_OK | MB_ICONERROR);
        UpdateDisplay();
        return;
    }

    g_is_light = is_light;
    UpdateDisplay(is_light ? L"Switched to light" : L"Switched to dark", false);
    g_anim_from_bg = CurrentBackground();
    g_anim_from_text = CurrentTextColor();
    g_anim_from_button = CurrentButtonColor();
    g_anim_from_button_text = CurrentButtonTextColor();
    g_anim_to_bg = is_light ? LightBackground() : DarkBackground();
    g_anim_to_text = is_light ? LightText() : DarkText();
    g_anim_to_button = is_light ? LightButton() : DarkButton();
    g_anim_to_button_text = is_light ? LightButtonText() : DarkButtonText();
    g_animation_frame = 0;
    ApplyWindowFrameTheme(g_window, is_light);
    SetTimer(g_window, TIMER_THEME_ANIMATION, 15, nullptr);
    RefreshTrayIcon();
    SetTimer(g_window, TIMER_CLEAR_HINT, 700, nullptr);
    BroadcastThemeChangedAsync();
}

void ShowTrayMenu(HWND hwnd) {
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, IDM_SHOW, L"Show window");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | (g_is_light ? MF_CHECKED : 0), IDM_LIGHT, L"Light mode");
    AppendMenuW(menu, MF_STRING | (!g_is_light ? MF_CHECKED : 0), IDM_DARK, L"Dark mode");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, IDM_EXIT, L"Exit");

    POINT point{};
    GetCursorPos(&point);
    SetForegroundWindow(hwnd);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON, point.x, point.y, 0, hwnd, nullptr);
    DestroyMenu(menu);
}

void ShowMainWindow(HWND hwnd) {
    ShowWindow(hwnd, SW_SHOW);
    ShowWindow(hwnd, SW_RESTORE);
    SetForegroundWindow(hwnd);
}

void EnableDpiAwareness() {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (!user32) {
        return;
    }

    using SetDpiAwarenessContextProc = BOOL(WINAPI*)(HANDLE);
    auto set_context = reinterpret_cast<SetDpiAwarenessContextProc>(
        GetProcAddress(user32, "SetProcessDpiAwarenessContext"));
    if (set_context) {
        set_context(reinterpret_cast<HANDLE>(-4));
        return;
    }

    SetProcessDPIAware();
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    static HFONT ui_font = nullptr;

    switch (message) {
        case WM_CREATE: {
            ui_font = SystemMessageFont();
            ReadAppMode(g_is_light);
            g_anim_from_bg = g_anim_to_bg = g_is_light ? LightBackground() : DarkBackground();
            g_anim_from_text = g_anim_to_text = g_is_light ? LightText() : DarkText();
            g_anim_from_button = g_anim_to_button = g_is_light ? LightButton() : DarkButton();
            g_anim_from_button_text = g_anim_to_button_text = g_is_light ? LightButtonText() : DarkButtonText();
            g_animation_frame = kAnimationFrames;
            SetWindowBrush(CurrentBackground());
            ApplyWindowFrameTheme(hwnd, g_is_light);

            g_subtitle = CreateWindowExW(
                0,
                L"STATIC",
                L"Change the Windows app color mode.",
                WS_CHILD | WS_VISIBLE,
                18,
                14,
                300,
                18,
                hwnd,
                nullptr,
                g_instance,
                nullptr);
            g_status_label = CreateWindowExW(
                0,
                L"STATIC",
                L"Current",
                WS_CHILD | WS_VISIBLE | SS_RIGHT,
                34,
                68,
                70,
                22,
                hwnd,
                nullptr,
                g_instance,
                nullptr);
            g_toggle = CreateWindowExW(
                0,
                L"BUTTON",
                L"Switch",
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                16,
                116,
                148,
                32,
                hwnd,
                reinterpret_cast<HMENU>(IDC_TOGGLE),
                g_instance,
                nullptr);
            g_about = CreateWindowExW(
                0,
                L"BUTTON",
                L"About",
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                174,
                116,
                70,
                32,
                hwnd,
                reinterpret_cast<HMENU>(IDC_ABOUT),
                g_instance,
                nullptr);
            g_exit = CreateWindowExW(
                0,
                L"BUTTON",
                L"Exit",
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                254,
                116,
                70,
                32,
                hwnd,
                reinterpret_cast<HMENU>(IDC_EXIT),
                g_instance,
                nullptr);

            SetControlFont(g_subtitle, ui_font);
            SetControlFont(g_status_label, ui_font);
            SetControlFont(g_toggle, ui_font);
            SetControlFont(g_about, ui_font);
            SetControlFont(g_exit, ui_font);

            AddTrayIcon(hwnd);
            UpdateDisplay(nullptr, false);
            return 0;
        }

        case WM_COMMAND: {
            switch (LOWORD(wparam)) {
                case IDC_TOGGLE:
                    SetModeAndRefresh(!g_is_light);
                    return 0;
                case IDC_LIGHT:
                    SetModeAndRefresh(true);
                    return 0;
                case IDC_DARK:
                    SetModeAndRefresh(false);
                    return 0;
                case IDC_ABOUT:
                    MessageBoxW(
                        hwnd,
                        L"ThemeSwitcher\nAuthor: lhb\nVersion: 1.0.0",
                        L"About",
                        MB_OK | MB_ICONINFORMATION);
                    return 0;
                case IDC_EXIT:
                    DestroyWindow(hwnd);
                    return 0;
                case IDM_SHOW:
                    ShowMainWindow(hwnd);
                    return 0;
                case IDM_LIGHT:
                    SetModeAndRefresh(true);
                    return 0;
                case IDM_DARK:
                    SetModeAndRefresh(false);
                    return 0;
                case IDM_EXIT:
                    DestroyWindow(hwnd);
                    return 0;
            }
            break;
        }

        case WM_TIMER:
            if (wparam == TIMER_CLEAR_HINT) {
                KillTimer(hwnd, TIMER_CLEAR_HINT);
                UpdateDisplay(nullptr, true);
                return 0;
            }
            if (wparam == TIMER_THEME_ANIMATION) {
                if (g_animation_frame < kAnimationFrames) {
                    ++g_animation_frame;
                    SetWindowBrush(CurrentBackground());
                    InvalidateChrome();
                } else {
                    KillTimer(hwnd, TIMER_THEME_ANIMATION);
                }
                return 0;
            }
            break;

        case WM_SIZE:
            if (wparam == SIZE_MINIMIZED) {
                ShowWindow(hwnd, SW_HIDE);
                return 0;
            }
            break;

        case WM_CLOSE:
            ShowWindow(hwnd, SW_HIDE);
            return 0;

        case kTrayMessage:
            if (lparam == WM_LBUTTONUP || lparam == WM_LBUTTONDBLCLK) {
                ShowMainWindow(hwnd);
            } else if (lparam == WM_RBUTTONUP || lparam == WM_CONTEXTMENU) {
                UpdateDisplay();
                ShowTrayMenu(hwnd);
            }
            return 0;

        case WM_SETTINGCHANGE:
            UpdateDisplay();
            return 0;

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC dc = BeginPaint(hwnd, &ps);
            RECT group_rect{16, 42, 324, 100};
            RECT title_rect{28, 38, 74, 52};
            RECT status_rect{116, 64, 296, 88};
            RECT status_inner{117, 65, 295, 87};
            COLORREF bg = CurrentBackground();
            COLORREF text = CurrentTextColor();

            FillRect(dc, &ps.rcPaint, g_window_brush);

            HPEN border_pen = CreatePen(PS_SOLID, 1, g_is_light ? GetSysColor(COLOR_3DSHADOW) : RGB(92, 92, 92));
            HGDIOBJ old_pen = SelectObject(dc, border_pen);
            HGDIOBJ old_brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
            Rectangle(dc, group_rect.left, group_rect.top, group_rect.right, group_rect.bottom);
            Rectangle(dc, status_rect.left, status_rect.top, status_rect.right, status_rect.bottom);
            SelectObject(dc, old_brush);
            SelectObject(dc, old_pen);
            DeleteObject(border_pen);

            SetBkMode(dc, OPAQUE);
            SetBkColor(dc, bg);
            SetTextColor(dc, text);
            SelectObject(dc, ui_font);
            DrawTextW(dc, L"Status", -1, &title_rect, DT_SINGLELINE | DT_LEFT | DT_VCENTER);
            DrawTextW(dc, g_status_text.c_str(), -1, &status_inner, DT_SINGLELINE | DT_CENTER | DT_VCENTER);

            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_DRAWITEM: {
            const DRAWITEMSTRUCT* item = reinterpret_cast<const DRAWITEMSTRUCT*>(lparam);
            if (!item || (item->CtlID != IDC_TOGGLE && item->CtlID != IDC_ABOUT && item->CtlID != IDC_EXIT)) {
                break;
            }

            HDC dc = item->hDC;
            RECT rect = item->rcItem;
            bool pressed = (item->itemState & ODS_SELECTED) != 0;
            bool focused = (item->itemState & ODS_FOCUS) != 0;

            COLORREF button = CurrentButtonColor();
            COLORREF text = CurrentButtonTextColor();
            COLORREF border = g_is_light ? RGB(150, 150, 150) : RGB(102, 102, 102);
            COLORREF focus_color = g_is_light ? RGB(0, 0, 0) : RGB(220, 220, 220);

            HBRUSH brush = CreateSolidBrush(button);
            FillRect(dc, &rect, brush);
            DeleteObject(brush);

            HPEN pen = CreatePen(PS_SOLID, 1, border);
            HGDIOBJ old_pen = SelectObject(dc, pen);
            HGDIOBJ old_brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
            Rectangle(dc, rect.left, rect.top, rect.right, rect.bottom);
            SelectObject(dc, old_brush);
            SelectObject(dc, old_pen);
            DeleteObject(pen);

            wchar_t caption[128]{};
            GetWindowTextW(item->hwndItem, caption, ARRAYSIZE(caption));
            if (pressed) {
                OffsetRect(&rect, 1, 1);
            }
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, text);
            SelectObject(dc, ui_font);
            DrawTextW(dc, caption, -1, &rect, DT_SINGLELINE | DT_CENTER | DT_VCENTER);

            if (focused) {
                RECT focus = item->rcItem;
                InflateRect(&focus, -4, -4);
                HPEN focus_pen = CreatePen(PS_DOT, 1, focus_color);
                HGDIOBJ old_focus_pen = SelectObject(dc, focus_pen);
                HGDIOBJ old_focus_brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
                Rectangle(dc, focus.left, focus.top, focus.right, focus.bottom);
                SelectObject(dc, old_focus_brush);
                SelectObject(dc, old_focus_pen);
                DeleteObject(focus_pen);
            }
            return TRUE;
        }

        case WM_CTLCOLORSTATIC: {
            HDC dc = reinterpret_cast<HDC>(wparam);
            HWND control = reinterpret_cast<HWND>(lparam);
            if (control == g_subtitle || control == g_status_label) {
                SetBkMode(dc, TRANSPARENT);
                SetTextColor(dc, CurrentTextColor());
                return reinterpret_cast<LRESULT>(g_window_brush);
            }
            break;
        }

        case WM_DESTROY:
            RemoveTrayIcon();
            if (ui_font && ui_font != GetStockObject(DEFAULT_GUI_FONT)) {
                DeleteObject(ui_font);
            }
            if (g_window_brush) {
                DeleteObject(g_window_brush);
                g_window_brush = nullptr;
            }
            PostQuitMessage(0);
            return 0;
    }

    return DefWindowProcW(hwnd, message, wparam, lparam);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show_command) {
    g_instance = instance;

    EnableDpiAwareness();

    WNDCLASSW wc{};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = instance;
    wc.lpszClassName = L"NativeThemeSwitcherWindow";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.hbrBackground = nullptr;

    if (!RegisterClassW(&wc)) {
        MessageBoxW(nullptr, L"Failed to register window class.", kAppName, MB_OK | MB_ICONERROR);
        return 1;
    }

    g_window = CreateWindowExW(
        0,
        wc.lpszClassName,
        kAppName,
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        340,
        200,
        nullptr,
        nullptr,
        instance,
        nullptr);

    if (!g_window) {
        MessageBoxW(nullptr, L"Failed to create window.", kAppName, MB_OK | MB_ICONERROR);
        return 1;
    }

    CenterWindow(g_window, 340, 200);
    ShowWindow(g_window, show_command);
    UpdateWindow(g_window);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    return static_cast<int>(msg.wParam);
}
