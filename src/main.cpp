// TaskbarCenter - centers Windows 10 taskbar buttons, event-driven, no CRT.
// Build: build.bat  (MSVC x64, /NODEFAULTLIB)

#ifndef UNICODE
#define UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <oleacc.h>
#include <intrin.h>

// ---------------------------------------------------------------- no-CRT shims
extern "C" {
#pragma function(memset)
void* __cdecl memset(void* d, int c, size_t n) { __stosb((unsigned char*)d, (unsigned char)c, n); return d; }
#pragma function(memcpy)
void* __cdecl memcpy(void* d, const void* s, size_t n) { __movsb((unsigned char*)d, (const unsigned char*)s, n); return d; }
}

// ---------------------------------------------------------------- constants
static const wchar_t kAppName[]  = L"TaskbarCenter";
static const wchar_t kRunKey[]   = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t kCfgKey[]   = L"Software\\TaskbarCenter";
static const wchar_t kMutex[]    = L"Local\\TaskbarCenter.SingleInstance";

enum : UINT_PTR { T_CENTER = 1, T_TRIM = 2, T_FIND = 3 };
enum : UINT { WM_TRAY = WM_APP + 1, ID_AUTOSTART = 101, ID_PAUSE = 102, ID_EXIT = 103 };
static const UINT kDebounceMs = 80;
static const UINT kTrimMs     = 3000;
static const UINT kFindMs     = 1000;

// ---------------------------------------------------------------- state
static HWND g_wnd, g_tray, g_sw, g_list;
static HWINEVENTHOOK g_hook1, g_hook2;
static UINT g_msgTaskbarCreated;
static bool g_paused, g_pending;
static NOTIFYICONDATAW g_nid;

// ---------------------------------------------------------------- helpers
static void StrCpy(wchar_t* d, const wchar_t* s) { while ((*d++ = *s++)) {} }

static bool FindTaskbar() {
    g_tray = FindWindowW(L"Shell_TrayWnd", nullptr);
    HWND rebar = g_tray ? FindWindowExW(g_tray, nullptr, L"ReBarWindow32", nullptr) : nullptr;
    g_sw   = rebar ? FindWindowExW(rebar, nullptr, L"MSTaskSwWClass", nullptr) : nullptr;
    g_list = g_sw ? FindWindowExW(g_sw, nullptr, L"MSTaskListWClass", nullptr) : nullptr;
    return g_list != nullptr;
}

static void ScheduleCenter() {
    if (g_paused || g_pending) return;
    g_pending = true;
    SetTimer(g_wnd, T_CENTER, kDebounceMs, nullptr);
}

static void CALLBACK WinEventProc(HWINEVENTHOOK, DWORD, HWND hwnd, LONG, LONG, DWORD, DWORD) {
    if (hwnd && (hwnd == g_list || hwnd == g_sw || hwnd == g_tray)) ScheduleCenter();
}

static void Unhook() {
    if (g_hook1) { UnhookWinEvent(g_hook1); g_hook1 = nullptr; }
    if (g_hook2) { UnhookWinEvent(g_hook2); g_hook2 = nullptr; }
}

static void Hook() {
    Unhook();
    if (!g_list) return;
    DWORD pid = 0, tid = GetWindowThreadProcessId(g_list, &pid);
    const DWORD fl = WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS;
    // CREATE, DESTROY, SHOW, HIDE, REORDER: buttons added/removed/pinned
    g_hook1 = SetWinEventHook(EVENT_OBJECT_CREATE, EVENT_OBJECT_REORDER, nullptr, WinEventProc, pid, tid, fl);
    // LOCATIONCHANGE: button resize, explorer relayout, taskbar moved
    g_hook2 = SetWinEventHook(EVENT_OBJECT_LOCATIONCHANGE, EVENT_OBJECT_LOCATIONCHANGE, nullptr, WinEventProc, pid, tid, fl);
}

// ---------------------------------------------------------------- measuring (MSAA)
static bool IsContainerRole(long r) {
    return r == ROLE_SYSTEM_TOOLBAR || r == ROLE_SYSTEM_GROUPING || r == ROLE_SYSTEM_LIST ||
           r == ROLE_SYSTEM_PANE || r == ROLE_SYSTEM_CLIENT || r == ROLE_SYSTEM_WINDOW;
}

// Updates *maxEdge with the far edge (right or bottom, screen coords) of every visible button.
static void Measure(IAccessible* acc, bool horiz, long* maxEdge, int depth) {
    long n = 0;
    if (FAILED(acc->get_accChildCount(&n)) || n <= 0) return;
    if (n > 1024) n = 1024;
    VARIANT* v = (VARIANT*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(VARIANT) * n);
    if (!v) return;
    long got = 0;
    if (SUCCEEDED(AccessibleChildren(acc, 0, n, v, &got))) {
        VARIANT self; self.vt = VT_I4; self.lVal = CHILDID_SELF;
        for (long i = 0; i < got; ++i) {
            long x = 0, y = 0, w = 0, h = 0;
            if (v[i].vt == VT_DISPATCH && v[i].pdispVal) {
                IAccessible* c = nullptr;
                if (SUCCEEDED(v[i].pdispVal->QueryInterface(IID_IAccessible, (void**)&c)) && c) {
                    VARIANT role; VariantInit(&role);
                    long cc = 0;
                    c->get_accRole(self, &role);
                    c->get_accChildCount(&cc);
                    if (depth < 2 && cc > 0 && role.vt == VT_I4 && IsContainerRole(role.lVal)) {
                        Measure(c, horiz, maxEdge, depth + 1);
                    } else {
                        c->accLocation(&x, &y, &w, &h, self);
                    }
                    VariantClear(&role);
                    c->Release();
                }
            } else if (v[i].vt == VT_I4) {
                acc->accLocation(&x, &y, &w, &h, v[i]);
            }
            if (w > 0 && h > 0) {
                long e = horiz ? x + w : y + h;
                if (e > *maxEdge) *maxEdge = e;
            }
            VariantClear(&v[i]);
        }
    }
    HeapFree(GetProcessHeap(), 0, v);
}

// ---------------------------------------------------------------- positioning
static void MoveList(int off, bool horiz) {
    RECT rs, rl;
    GetWindowRect(g_sw, &rs);
    GetWindowRect(g_list, &rl);
    POINT p = { horiz ? rs.left + off : rl.left, horiz ? rl.top : rs.top + off };
    POINT cur = { rl.left, rl.top };
    MapWindowPoints(HWND_DESKTOP, g_sw, &p, 1);
    MapWindowPoints(HWND_DESKTOP, g_sw, &cur, 1);
    if (p.x == cur.x && p.y == cur.y) return;
    SetWindowPos(g_list, nullptr, p.x, p.y, 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS | SWP_NOSENDCHANGING);
}

static bool IsHoriz() {
    RECT rt; GetWindowRect(g_tray, &rt);
    return (rt.right - rt.left) >= (rt.bottom - rt.top);
}

static void Restore() {
    if (g_list && IsWindow(g_list) && IsWindow(g_sw)) MoveList(0, IsHoriz());
}

static void Center() {
    if (g_paused) return;
    if (!g_list || !IsWindow(g_list) || !IsWindow(g_sw) || !IsWindow(g_tray)) {
        if (!FindTaskbar()) { SetTimer(g_wnd, T_FIND, kFindMs, nullptr); return; }
        Hook();
    }
    RECT rt, rs, rl;
    GetWindowRect(g_tray, &rt);
    GetWindowRect(g_sw, &rs);
    GetWindowRect(g_list, &rl);
    const bool horiz = (rt.right - rt.left) >= (rt.bottom - rt.top);

    IAccessible* acc = nullptr;
    if (FAILED(AccessibleObjectFromWindow(g_list, (DWORD)OBJID_CLIENT, IID_IAccessible, (void**)&acc)) || !acc)
        return;
    const long base = horiz ? rl.left : rl.top;
    long maxEdge = base;
    Measure(acc, horiz, &maxEdge, 0);
    acc->Release();

    const int extent   = (int)(maxEdge - base);                       // total button length
    const int swStart  = horiz ? rs.left : rs.top;
    const int swLen    = horiz ? rs.right - rs.left : rs.bottom - rs.top;
    const int scrMid   = horiz ? (rt.left + rt.right) / 2 : (rt.top + rt.bottom) / 2;

    int off = scrMid - extent / 2 - swStart;                           // true screen center
    if (off > swLen - extent) off = swLen - extent;                    // don't cover the tray
    if (off < 0 || extent <= 0) off = 0;                               // overflow -> native layout
    MoveList(off, horiz);

    SetTimer(g_wnd, T_TRIM, kTrimMs, nullptr);
}

// ---------------------------------------------------------------- settings
static bool GetAutostart() {
    return RegGetValueW(HKEY_CURRENT_USER, kRunKey, kAppName, RRF_RT_REG_SZ, nullptr, nullptr, nullptr) == ERROR_SUCCESS;
}

static void SetAutostart(bool on) {
    if (!on) { RegDeleteKeyValueW(HKEY_CURRENT_USER, kRunKey, kAppName); return; }
    wchar_t buf[MAX_PATH + 3];
    buf[0] = L'"';
    DWORD n = GetModuleFileNameW(nullptr, buf + 1, MAX_PATH);
    if (!n || n >= MAX_PATH) return;
    buf[n + 1] = L'"'; buf[n + 2] = 0;
    RegSetKeyValueW(HKEY_CURRENT_USER, kRunKey, kAppName, REG_SZ, buf, (DWORD)((n + 3) * sizeof(wchar_t)));
}

static bool LoadPaused() {
    DWORD v = 0, cb = sizeof(v);
    RegGetValueW(HKEY_CURRENT_USER, kCfgKey, L"Paused", RRF_RT_REG_DWORD, nullptr, &v, &cb);
    return v != 0;
}

static void SavePaused(bool p) {
    DWORD v = p ? 1 : 0;
    RegSetKeyValueW(HKEY_CURRENT_USER, kCfgKey, L"Paused", REG_DWORD, &v, sizeof(v));
}

// ---------------------------------------------------------------- tray icon
static void UpdateTip() {
    StrCpy(g_nid.szTip, g_paused ? L"TaskbarCenter (Tạm dừng)" : L"TaskbarCenter");
    g_nid.uFlags = NIF_TIP;
    Shell_NotifyIconW(NIM_MODIFY, &g_nid);
}

static void AddTrayIcon() {
    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = g_wnd;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAY;
    if (!g_nid.hIcon) {
        g_nid.hIcon = (HICON)LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON,
                                        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
        if (!g_nid.hIcon) g_nid.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    }
    StrCpy(g_nid.szTip, g_paused ? L"TaskbarCenter (Tạm dừng)" : L"TaskbarCenter");
    Shell_NotifyIconW(NIM_ADD, &g_nid);
}

static void SetPaused(bool p) {
    g_paused = p;
    SavePaused(p);
    if (p) {
        KillTimer(g_wnd, T_CENTER); g_pending = false;
        Unhook();
        Restore();
    } else {
        if (FindTaskbar()) Hook();
        ScheduleCenter();
    }
    UpdateTip();
}

static void ShowMenu() {
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING | (GetAutostart() ? MF_CHECKED : 0), ID_AUTOSTART, L"Khởi động cùng Windows");
    AppendMenuW(m, MF_STRING | (g_paused ? MF_CHECKED : 0), ID_PAUSE, L"Tạm dừng");
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, ID_EXIT, L"Thoát");
    POINT pt; GetCursorPos(&pt);
    SetForegroundWindow(g_wnd);
    UINT cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, pt.x, pt.y, 0, g_wnd, nullptr);
    PostMessageW(g_wnd, WM_NULL, 0, 0);
    DestroyMenu(m);
    switch (cmd) {
        case ID_AUTOSTART: SetAutostart(!GetAutostart()); break;
        case ID_PAUSE:     SetPaused(!g_paused); break;
        case ID_EXIT:      DestroyWindow(g_wnd); break;
    }
    SetTimer(g_wnd, T_TRIM, kTrimMs, nullptr);
}

// ---------------------------------------------------------------- window proc
static LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_TIMER:
        if (wp == T_CENTER) { KillTimer(h, T_CENTER); g_pending = false; Center(); }
        else if (wp == T_TRIM) { KillTimer(h, T_TRIM); SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1); }
        else if (wp == T_FIND) {
            if (FindTaskbar()) { KillTimer(h, T_FIND); if (!g_paused) { Hook(); ScheduleCenter(); } }
        }
        return 0;
    case WM_TRAY:
        if (LOWORD(lp) == WM_RBUTTONUP || LOWORD(lp) == WM_CONTEXTMENU) ShowMenu();
        return 0;
    case WM_DISPLAYCHANGE:
    case WM_SETTINGCHANGE:
    case WM_DPICHANGED:
        ScheduleCenter();
        break;
    case WM_DESTROY:
        Unhook();
        Restore();
        Shell_NotifyIconW(NIM_DELETE, &g_nid);
        PostQuitMessage(0);
        return 0;
    default:
        if (msg == g_msgTaskbarCreated && msg) {   // explorer restarted
            g_list = nullptr;
            AddTrayIcon();
            if (FindTaskbar()) { if (!g_paused) { Hook(); ScheduleCenter(); } }
            else SetTimer(h, T_FIND, kFindMs, nullptr);
            return 0;
        }
    }
    return DefWindowProcW(h, msg, wp, lp);
}

// ---------------------------------------------------------------- entry
static int Run() {
    HANDLE mtx = CreateMutexW(nullptr, TRUE, kMutex);
    if (!mtx || GetLastError() == ERROR_ALREADY_EXISTS) return 0;

    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE))) return 1;

    HINSTANCE inst = GetModuleHandleW(nullptr);
    WNDCLASSW wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.lpszClassName = kAppName;
    if (!RegisterClassW(&wc)) return 1;
    // Hidden top-level window (message-only windows don't get broadcasts like TaskbarCreated).
    g_wnd = CreateWindowExW(WS_EX_TOOLWINDOW, kAppName, kAppName, WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, inst, nullptr);
    if (!g_wnd) return 1;

    g_msgTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    ChangeWindowMessageFilterEx(g_wnd, g_msgTaskbarCreated, MSGFLT_ALLOW, nullptr);

    g_paused = LoadPaused();
    AddTrayIcon();
    if (FindTaskbar()) { if (!g_paused) { Hook(); ScheduleCenter(); } }
    else SetTimer(g_wnd, T_FIND, kFindMs, nullptr);
    SetTimer(g_wnd, T_TRIM, kTrimMs, nullptr);

    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); }

    CoUninitialize();
    CloseHandle(mtx);
    return 0;
}

extern "C" void WINAPI EntryPoint() { ExitProcess((UINT)Run()); }
