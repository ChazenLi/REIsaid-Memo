#pragma once
void beginShot();
void menu();
void acquire(HWND, POINT, bool, bool deep = false);
void choosePicture(W path = {});
void dismiss();
void notice(POINT, W, W label = {});
bool barWanted = true, expanded = false, leftWing = true;
bool translationTools = false;
enum BarCommand { SwitchTools = 7, QuickEntry, NewTask, ShowBoard };
#include "album.hpp"
constexpr int wing = 370, barW = frameSizes[0] + wing, barH = frameSizes[0];
constexpr UINT_PTR ballClickTimer = 32;
int ballSize() { return frameSizes[cfg.frame]; }
int wingTop() { return (ballSize() - 60) / 2; }
void toggleGlobal();
void paintBar(Glass &g, int hot = 0, bool open = true, bool left = true, W path = L"firefox.exe",
              bool enabled = true) {
    float x = open && left ? wing : 0;
    float t = left ? 0 : ballSize();
    bool error = translationTools && state == State::Failed;
    const auto halo = hud::now();
    g.d->Clear(ColorF(translationTools ? 0x243963 : memo::background));
    g.d->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    if (cfg.frame) album::paint(g, x, float(ballSize()), halo, hot == 1);
    else {
        float s = float(ballSize());
        g.logo(x,0,s,false,0xffffff,memo::currentPortrait());
        memo::skin::ring(g,x+s/2,s/2,s*.47f,0xffffff,s*.065f);
        if (translationTools || hud::active(state) || error)
            hud::ring(g,x+s/2,s/2,halo,hot==1,s/60);
        else memo::skin::ring(g,x+s/2,s/2,s*.48f,hot==1?memo::skin::cobalt:0xabc1eb,1.5f);
    }
    int count = memo::pendingCount();
    if (count) {
        float cx = x + ballSize() - 19;
        bool due = memo::ringing >= 0;
        g.dot(cx, 17, 11, 11, 0xffffff);
        g.dot(cx, 17, 9.5f, 9.5f, due ? 0xd6566f : memo::skin::cobalt);
        g.text(count > 9 ? L"9+" : to_wstring(count), cx - 10, 9, 20, 11.5f, 0xffffff, true, true);
    }
    if (!open) return;
    D2D1_MATRIX_3X2_F previous;
    g.d->GetTransform(&previous);
    g.d->SetTransform(Matrix3x2F::Translation(0, float(wingTop())) * previous);
    g.box(t+1,2,wing-2,56,13,translationTools ? 0x243963 : 0xffffff,1,translationTools ? 0x506a94 : 0xc9d7ed);
    W name = appName(path);
    if (name == L"Mozilla Firefox")
        name = L"Firefox";
    if (name.size() > 14)
        name = name.substr(0, 13) + L"…";
    W msg = name + L" · 全局划词";
    if (!enabled)
        msg = cfg.automatic ? name + L" · 已排除" : L"全局划词已暂停";
    if (!translationTools) {
        msg = memo::ringing >= 0 ? memo::alertLine : memo::voice(time(nullptr));
        if (memo::ringing < 0 && (memo::book.focusUntil || memo::book.focusReady))
            msg = memo::focusLabel(memo::book, time(nullptr));
    }

    if (translationTools && !detail.empty() && (error || hud::active(state) || (enabled && path == lastPath)))
        msg = detail;
    unsigned mark = translationTools ? (error ? halo.light : ice) : memo::ringing >= 0 ? memo::skin::rose : memo::skin::teal;
    g.dot(t+18,16,3.5f,3.5f,mark);
    g.text(msg,t+30,7,235,12,translationTools ? (error ? 0xffddd8 : paper) : memo::muted,true);
    g.box(t+273,5,87,20,9,hot==SwitchTools ? 0xdce7ff : translationTools ? 0x354f7c : memo::skin::pale);
    g.text(translationTools ? L"‹  返回便签" : cfg.automatic ? L"翻译 · 自动开" : L"翻译工具  ›", t+273,6,87,12,
           translationTools&&hot!=SwitchTools ? paper : memo::skin::cobalt,true,true);
    if (!translationTools) {
        W labels[] = {L"悬浮速记", L"新建待办", L"桌面便签"};
        int icons[] = {memo::Quick,memo::Add,memo::Note};
        for (int i=0;i<3;i++) {
            float a = t+8+i*118;
            bool over = hot == QuickEntry+i;
            if (over) g.box(a,27,114,26,8,memo::skin::pale);
            if (i) g.stroke(a-2,32,a-2,48,memo::skin::border);
            memo::skin::icon(g,icons[i],a+24,40,memo::skin::cobalt);
            g.text(labels[i],a+40,30,74,13,over?memo::skin::cobalt:memo::ink,true);
        }
        g.d->SetTransform(previous);
        return;
    }
    const wchar_t *names[] = {L"译选区", L"解读选区", L"截图翻译", L"打开整图",
                              cfg.automatic ? L"全局暂停" : L"全局开启"};
    unsigned colors[] = {ice, secondary, secondary, secondary, cfg.automatic ? 0xffaaa2 : ice};
    for (int i = 0; i < 5; i++) {
        float a = t + 9 + i * 71;
        g.box(a, 27, 66, 25, 8, hot == i + 2 ? soft : colors[i]);
        g.text(names[i], a, 31, 66, 12, colors[i] == secondary && hot != i + 2 ? paper : outline, true, true);
    }
    g.d->SetTransform(previous);
}
void shapeBar(int x, int y, int d) {
    int ball = ballSize();
    auto u = [&](int i) { return MulDiv(i, d, 96); };
    int start = expanded && leftWing ? u(wing) : 0;
    auto r = cfg.frame ? CreateRoundRectRgn(start, 0, start + u(ball) + 1, u(ball) + 1, u(32), u(32))
                       : CreateEllipticRgn(start, 0, start + u(ball) + 1, u(ball) + 1);
    if (expanded) {
        int t = leftWing ? 0 : u(ball);
        auto wingR = CreateRoundRectRgn(t, u(wingTop()+1), t + u(wing) + 1, u(wingTop()+59), u(24), u(24));
        CombineRgn(r, r, wingR, RGN_OR);
        DeleteObject(wingR);
    }
    SetWindowRgn(bar, r, FALSE);
    SetWindowPos(bar, HWND_TOPMOST, x - start, y, u(ball + (expanded ? wing : 0)), u(ball), SWP_NOACTIVATE);
    InvalidateRect(bar, nullptr, FALSE);
}
void expandBar(bool open) {
    if (open == expanded)
        return;
    RECT r;
    GetWindowRect(bar, &r);
    int dpi = GetDpiForWindow(bar);
    int x = r.left + (expanded && leftWing ? MulDiv(wing, dpi, 96) : 0);
    MONITORINFO mi{};
    mi.cbSize = sizeof mi;
    GetMonitorInfoW(MonitorFromWindow(bar, MONITOR_DEFAULTTONEAREST), &mi);
    auto a = mi.rcWork;
    int side = MulDiv(ballSize(), dpi, 96), span = MulDiv(wing, dpi, 96);
    leftWing = x - a.left >= span || x - a.left >= a.right - x - side;
    if (open && a.right - a.left >= side + span)
        x = clamp<LONG>(x, a.left + (leftWing ? span : 0), a.right - side - (leftWing ? 0 : span));
    expanded = open;
    translationTools = false;
    shapeBar(x, r.top, dpi);
}
void resizeBar() {
    expandBar(false);
    RECT r{};
    GetWindowRect(bar, &r);
    MONITORINFO mi{};
    mi.cbSize = sizeof mi;
    GetMonitorInfoW(MonitorFromWindow(bar, MONITOR_DEFAULTTONEAREST), &mi);
    auto a = mi.rcWork;
    int dpi = GetDpiForWindow(bar), b = MulDiv(ballSize(), dpi, 96);
    shapeBar(clamp((r.left+r.right-b)/2, a.left, max(a.left,a.right-b)),
             clamp((r.top+r.bottom-b)/2, a.top, max(a.top,a.bottom-b)), dpi);
}
void placeBar() {
    int ball = ballSize();
    RECT a{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &a, 0);
    int dpi = GetDpiForWindow(bar);
    expanded = false;
    translationTools = false;
    shapeBar(max(a.left, a.right - MulDiv(ball + 20, dpi, 96)),
             max(a.top, a.bottom - MulDiv(ball + 70, dpi, 96)), dpi);
    ShowWindow(bar, SW_SHOWNOACTIVATE);
}
int barAction(int x, int y) {
    if (!expanded)
        return 1;
    int ball = ballSize();
    if (leftWing ? x >= wing : x < ball)
        return 1;
    y -= wingTop();
    int u = leftWing ? x : x - ball;
    if (y >= 4 && y < 24 && u >= 274 && u < 362) return SwitchTools;
    if (!translationTools)
        return y >= 24 && y < 52 && u >= 7 && u < 361 ? QuickEntry + (u - 7) / 118 : 0;
    return y >= 24 && y < 52 && u >= 7 && u < 362 ? 2 + (u - 7) / 71 : 0;
}
LRESULT CALLBACK barProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    static int hot = 0, pressed = 0;
    static HWND src;
    static POINT down{}, offset{};
    static bool moving;
    static bool waitingClick;
    auto cancelClick = [&] {
        waitingClick = false;
        KillTimer(h, ballClickTimer);
    };
    int dpi = GetDpiForWindow(h);
    int action = barAction(MulDiv(GET_X_LPARAM(l), 96, dpi), MulDiv(GET_Y_LPARAM(l), 96, dpi));
    switch (m) {
    case WM_DROPFILES: {
        HDROP drop = (HDROP)w;
        wchar_t path[32768]{};
        bool one = DragQueryFileW(drop, 0xffffffff, nullptr, 0) == 1 && DragQueryFileW(drop, 0, path, 32768);
        DragFinish(drop);
        expandBar(false);
        if (one)
            choosePicture(path);
        else
            MessageBoxW(h, L"请一次拖入一张图片。", L"整图翻译", MB_OK);
        return 0;
    }
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        auto dc = BeginPaint(h, &ps);
        RECT r;
        GetClientRect(h, &r);
        auto path = expanded ? process(GetForegroundWindow()) : lastPath;
        glassDC(dc, r, dpi, [&](Glass &g) { paintBar(g, hot, expanded, leftWing, path, cfg.allows(path)); });
        EndPaint(h, &ps);
        return 0;
    }
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT ev{sizeof ev, TME_LEAVE, h, 0};
        TrackMouseEvent(&ev);
        if (pressed == 1) {
            POINT p;
            GetCursorPos(&p);
            if (!moving && (abs(p.x - down.x) > 4 || abs(p.y - down.y) > 4)) {
                moving = true;
                cancelClick();
                expandBar(false);
                SetTimer(h, 9, 16, nullptr);
            }
            return 0;
        }
        KillTimer(h, 8);
        if (!pressed && action == 1)
            expandBar(true);
        SetCursor(LoadCursorW(nullptr, IDC_HAND));
        if (hot != action) {
            hot = action;
            InvalidateRect(h, nullptr, FALSE);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        hot = 0;
        SetTimer(h, 8, 320, nullptr);
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_WINDOWPOSCHANGED:
        if (memo::bubble && IsWindowVisible(memo::bubble)) memo::placeBubble();
        break;
    case WM_SHOWWINDOW:
        if (!w) cancelClick();
        hud::schedule(w != 0);
        break;
    case WM_TIMER: {
        if (w == ballClickTimer) {
            if (waitingClick && !pressed) {
                cancelClick();
                if (IsWindowVisible(h) && !IsWindowVisible(overlay)) memo::quickNote();
            }
            return 0;
        }
        if (w == hud::timer) {
            tickHud();
            return 0;
        }
        POINT p;
        GetCursorPos(&p);
        if (w == 8) {
            KillTimer(h, 8);
            if (!pressed && WindowFromPoint(p) != h)
                expandBar(false);
        }
        if (w == 9 && moving) {
            if (!(GetAsyncKeyState(VK_LBUTTON) & 0x8000)) {
                ReleaseCapture();
                moving = false;
                pressed = 0;
                KillTimer(h, 9);
                return 0;
            }
            MONITORINFO mi{};
            mi.cbSize = sizeof mi;
            GetMonitorInfoW(MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST), &mi);
            RECT a = mi.rcWork;
            int b = MulDiv(ballSize(), dpi, 96);
            SetWindowPos(h, HWND_TOPMOST, clamp(p.x - offset.x, a.left, max(a.left, a.right - b)),
                         clamp(p.y - offset.y, a.top, max(a.top, a.bottom - b)), 0, 0, SWP_NOACTIVATE | SWP_NOSIZE);
        }
        return 0;
    }
    case WM_LBUTTONDOWN:
        if (action != 1) cancelClick();
        if (!action)
            return 0;
        pressed = action;
        src = GetForegroundWindow();
        moving = false;
        GetCursorPos(&down);
        offset = {GET_X_LPARAM(l) - (expanded && leftWing ? MulDiv(wing, dpi, 96) : 0), GET_Y_LPARAM(l)};
        SetCapture(h);
        return 0;
    case WM_LBUTTONUP: {
        int old = pressed;
        bool drag = moving;
        pressed = 0;
        moving = false;
        KillTimer(h, 9);
        ReleaseCapture();
        RECT r;
        GetClientRect(h, &r);
        if (drag || !old || old != action || !PtInRect(&r, {GET_X_LPARAM(l), GET_Y_LPARAM(l)}))
            return 0;
        if (action == SwitchTools) {
            translationTools = !translationTools;
            InvalidateRect(h, nullptr, FALSE);
            return 0;
        }
        if (action == 6) {
            toggleGlobal();
            return 0;
        }
        expandBar(false);
        if (action == QuickEntry) { memo::quickNote(); return 0; }
        if (action == NewTask) { memo::compose(true); return 0; }
        if (action == ShowBoard) { memo::showBoard(); return 0; }
        if (action == 1) {
            if (waitingClick) {
                cancelClick();
                memo::showBoard();
            } else {
                waitingClick = SetTimer(h, ballClickTimer, GetDoubleClickTime(), nullptr) != 0;
                if (!waitingClick) memo::quickNote();
            }
            return 0;
        }
        if (action == 5) {
            choosePicture();
            return 0;
        }
        if (action == 4) {
            beginShot();
            return 0;
        }
        POINT p;
        GetCursorPos(&p);
        if (src == GetForegroundWindow() && src && process(src) != process(mainWin)) {
            acquire(src, p, true, action == 3);
        } else
            notice(p, L"请先在阅读器里选中文字，再点「译选区」。");
        return 0;
    }
    case WM_CAPTURECHANGED:
        pressed = 0;
        moving = false;
        KillTimer(h, 9);
        return 0;
    case WM_RBUTTONUP:
        cancelClick();
        expandBar(false);
        menu();
        return 0;
    case WM_DPICHANGED: {
        RECT r = *(RECT *)l;
        expanded = false;
        shapeBar(r.left, r.top, LOWORD(w));
        return 0;
    }
    case WM_CLOSE:
        barWanted = false;
        ShowWindow(h, SW_HIDE);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
