#pragma once
void beginShot();
void menu();
void acquire(HWND, POINT, bool, bool deep = false);
void choosePicture(W path = {});
void dismiss();
void notice(POINT, W, W label = {});
bool barWanted = true, expanded = false, leftWing = true;
constexpr int ball = 60, wing = 370, barW = ball + wing, barH = ball;
void toggleGlobal();
void paintBar(Glass &g, int hot = 0, bool open = true, bool left = true, W path = L"firefox.exe",
              bool enabled = true) {
    float x = open && left ? wing : 0;
    float t = left ? 0 : ball;
    bool error = state == State::Failed;
    const auto halo = hud::now();
    g.d->Clear(ColorF(navy));
    hud::portrait(g, x, 0, 60, halo, hot == 1);
    if (!open)
        return;
    g.cel(t + 2, 3, wing - 6, 51, 12, blue, 3, 2);
    hud::rim(g, t + 3.3f, 4.3f, wing - 8.6f, 48.4f, 10.7f, halo);
    W name = appName(path);
    if (name == L"Mozilla Firefox")
        name = L"Firefox";
    if (name.size() > 14)
        name = name.substr(0, 13) + L"…";
    W msg = name + L" · 全局划词";
    if (!enabled)
        msg = cfg.automatic ? name + L" · 已排除" : L"全局划词已暂停";

    if (!detail.empty() && (error || hud::active(state) || (enabled && path == lastPath)))
        msg = detail;
    g.dot(t + 15, 15, 4, 4, error ? halo.light : enabled ? ice : signal, 1.3f);
    g.text(msg, t + 25, 6, 203, 12, error ? 0xffddd8 : paper, true);
    hud::rail(g, t + 231, 8, 40, halo);
    g.text(L"零语  /  00", t + 281, 5, 78, 13, paper, true);
    const wchar_t *names[] = {L"译选区", L"解读选区", L"截图翻译", L"打开整图",
                              cfg.automatic ? L"全局暂停" : L"全局开启"};
    unsigned colors[] = {ice, paper, soft, paper, cfg.automatic ? 0xffaaa2 : ice};
    for (int i = 0; i < 5; i++) {
        float a = t + 9 + i * 71;
        g.cel(a, 26, 65, 22, 4, hot == i + 2 ? 0xffffff : colors[i], 1.3f, 1.25f);
        g.text(names[i], a, 28, 65, 12, outline, true, true);
    }
}
void shapeBar(int x, int y, int d) {
    auto u = [&](int i) { return MulDiv(i, d, 96); };
    int start = expanded && leftWing ? u(wing) : 0;
    auto r = CreateEllipticRgn(start, 0, start + u(ball) + 1, u(ball) + 1);
    if (expanded) {
        int t = leftWing ? 0 : u(ball);
        auto wingR = CreateRoundRectRgn(t, u(1), t + u(wing) + 1, u(59), u(24), u(24));
        CombineRgn(r, r, wingR, RGN_OR);
        DeleteObject(wingR);
    }
    SetWindowRgn(bar, r, FALSE);
    SetWindowPos(bar, HWND_TOPMOST, x - start, y, u(expanded ? barW : ball), u(ball), SWP_NOACTIVATE);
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
    leftWing = x - mi.rcWork.left >= MulDiv(wing, dpi, 96);
    expanded = open;
    shapeBar(x, r.top, dpi);
}
void placeBar() {
    RECT a{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &a, 0);
    int dpi = GetDpiForWindow(bar);
    expanded = false;
    shapeBar(a.right - MulDiv(ball + 20, dpi, 96), a.bottom - MulDiv(ball + 70, dpi, 96), dpi);
    ShowWindow(bar, SW_SHOWNOACTIVATE);
}
int barAction(int x, int y) {
    if (!expanded)
        return 1;
    if (leftWing ? x >= wing : x < ball)
        return 1;
    int u = leftWing ? x : x - ball;
    return y >= 24 && u >= 7 && u < 362 ? 2 + (u - 7) / 71 : 0;
}
LRESULT CALLBACK barProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    static int hot = 0, pressed = 0;
    static HWND src;
    static POINT down{}, offset{};
    static bool moving;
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
    case WM_SHOWWINDOW:
        hud::schedule(w != 0);
        break;
    case WM_TIMER: {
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
            int b = MulDiv(ball, dpi, 96);
            SetWindowPos(h, HWND_TOPMOST, clamp(p.x - offset.x, a.left, a.right - b),
                         clamp(p.y - offset.y, a.top, a.bottom - b), 0, 0, SWP_NOACTIVATE | SWP_NOSIZE);
        }
        return 0;
    }
    case WM_LBUTTONDOWN:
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
        if (action == 6) {
            toggleGlobal();
            return 0;
        }
        expandBar(false);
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
            notice(p, L"请先在阅读器里选中文字，再单击悬浮球。");
        return 0;
    }
    case WM_CAPTURECHANGED:
        pressed = 0;
        moving = false;
        KillTimer(h, 9);
        return 0;
    case WM_RBUTTONUP:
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
