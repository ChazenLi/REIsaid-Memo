#pragma once
#include "settings.hpp"
#include "hud.hpp"
#include <windowsx.h>
#include "equations.hpp"
#include "markdown.hpp"
int hoverAction = 0;
ComPtr<ID2D1RenderTarget> target;
using namespace D2D1;
Job active;
bool pinned = false;
W output;
float scale = 1, scrollY = 0, maxY = 0;
int cardWidth = 398, cardHeight = 188;
atomic_int running = 0;
W savedViews[3];
float viewScroll[3]{};
int previousView = -1;
bool canGoBack() { return previousView >= 0 && !savedViews[previousView].empty(); }
void clearViews() {
    previousView = -1;
    for (float &y : viewScroll)
        y = 0;
    for (auto &v : savedViews)
        v.clear();
}
enum class Phase { Waiting, Answer, Notice };
Phase phase = Phase::Answer;
equations::Document mathDoc;
bool rawMath = false, pendingReply = false;
bool mathAnswer() { return phase == Phase::Answer && equations::marked(output); }
bool mathSwitch(float x, float y, float width) {
    return mathAnswer() && y >= 12 && y <= 42 && x > width - 175 && x < width - 120;
}
bool panMath(float x, float y, float width, float height, float dir = 0, bool move = false) {
    return mathAnswer() && !rawMath && x >= 23 && x <= width - 23 && y > 65 && y < height - 52 &&
           mathDoc.pan(x - 23, y - 72 + scrollY, dir, move);
}
ULONGLONG entered = 0;
bool animate = false;
W copyHint, exportHint;
void exportMarkdown();
bool canExport() { return active.id && phase == Phase::Answer && !pendingReply && !output.empty(); }
notes::Note snapshotNote() {
    notes::Note note{active.image.empty() ? active.text : W{},
                     {savedViews[0], savedViews[1], savedViews[2]},
                     active.view()};
    note.replies[note.current] = output;
    return note;
}
float exportInset(float width) { return min(330.f, width - 10); }
constexpr UINT_PTR motionTimer = 21, hintTimer = 22;
constexpr unsigned transitionMs = 160;
void syncMotion() {
    KillTimer(card, motionTimer);
    animate = motionAllowed();
    if (animate) {
        if (phase == Phase::Waiting)
            SetTimer(card, motionTimer, 180, nullptr);
        else if (GetTickCount64() - entered < transitionMs)
            SetTimer(card, motionTimer, 16, nullptr);
    }
    InvalidateRect(card, nullptr, FALSE);
}
void present(Phase p) {
    phase = p;
    copyHint.clear();
    exportHint.clear();
    KillTimer(card, hintTimer);
    entered = GetTickCount64();
    syncMotion();
}
float rise(ULONGLONG elapsed) {
    if (elapsed >= transitionMs)
        return 0;
    float a = 1.f - float(elapsed) / transitionMs;
    return 5.f * a * a * a;
}
W speaker() {
    if (phase == Phase::Notice)
        return L"绫波丽说";
    if (phase == Phase::Waiting)
        return L"绫波丽";
    if (active.example)
        return L"绫波丽举例说";
    return active.deep ? L"绫波丽解释道" : L"绫波丽说";
}
int footerAction(float x, float y, float width, float height) {
    if (y < height - 41 || y > height - 4)
        return 0;
    float edge = width - x;
    if (canExport() && edge >= 257 && edge <= exportInset(width) + 1)
        return 8;
    if (edge >= 18 && edge <= 108)
        return 4;
    if (edge >= 112 && edge <= 188 && active.id && phase == Phase::Answer)
        return 5;
    if (edge >= 192 && edge <= 252)
        return 3;
    return 0;
}
bool customSize = false, sizing = false, above = false;
POINT anchor{}, sizeStart{};
SIZE oldSize{};
float bodyHeight(float width, ID2D1SolidColorBrush *ink = nullptr) {
    if (mathAnswer() && !rawMath) {
        try {
            mathDoc.layout(output, max(1.f, width - 46), pendingReply);
            float top = 72 - (ink ? scrollY : 0.f);
            if (ink)
                mathDoc.draw(target.Get(), ink, 23, top, cardHeight / scale - 52);
            return top + mathDoc.height;
        } catch (...) {
            mathDoc = {};
        }
    }
    auto label = [&](const W &s, float x, float y, float w, float size, unsigned color, bool strong = false,
                     bool wrap = false) {
        ComPtr<IDWriteTextFormat> fmt;
        ComPtr<IDWriteTextLayout> layout;
        if (FAILED(fonts->CreateTextFormat(L"Microsoft YaHei UI", nullptr,
                                           strong ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
                                           DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size,
                                           L"zh-CN", &fmt)))
            return 0.f;
        if (!wrap)
            fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        if (FAILED(fonts->CreateTextLayout(s.c_str(), s.size(), fmt.Get(), w, 100000, &layout)))
            return 0.f;
        if (ink) {
            ink->SetColor(ColorF(color));
            target->DrawTextLayout(Point2F(x, y), layout.Get(), ink);
        }
        DWRITE_TEXT_METRICS met{};
        layout->GetMetrics(&met);
        return met.height;
    };
    auto line = [&](float x, float y, float end, unsigned color, float thick = 1) {
        if (!ink)
            return;
        ink->SetColor(ColorF(color));
        target->DrawLine(Point2F(x, y), Point2F(end, y), ink, thick);
    };
    float y = 72 - (ink ? scrollY : 0.f);
    bool term = !mathAnswer() && phase == Phase::Answer && !active.example && active.text.size() <= 52 &&
                !active.text.empty() && !active.deep;
    auto split = output.find(L'\n');
    bool lead = term && split < 48;
    if (lead)
        y += label(output.substr(0, split), 23, y, width - 46, 21, paper, true, true) + 4;
    if (term)
        y += label(active.text, 23, y, width - 46, 14, hint, false, true) + 6;
    if (term) {
        line(23, y, width - 23, border);
        y += 9;
    }
    y += label(lead ? trim(output.substr(split + 1)) : output, 23, y, width - 46, 16, paper, false, true);

    return y;
}
SIZE desiredSize(int workW, int workH) {
    int dip = mathAnswer() ? 536
              : active.example || active.deep || !active.image.empty() || active.text.size() > 180 ||
                      output.size() > 280
                  ? 506
              : active.text.size() > 52 || output.size() > 90 ? 424
                                                              : 354;
    int w = min(workW, int(dip * scale));
    int fit = int((bodyHeight(w / scale) + 61) * scale + .99f);
    int limit = min(workH, max(int(182 * scale), int(workH * .68f)));
    return {w, min(limit, max(int(176 * scale), fit))};
}
void positionCard(int x, int y, int w, int h) {
    if (w != cardWidth || h != cardHeight || !IsWindowVisible(card)) {
        target.Reset();
        cardWidth = w;
        cardHeight = h;
        SetWindowRgn(card, CreateRoundRectRgn(0, 0, w + 1, h + 1, int(30 * scale), int(30 * scale)), FALSE);
    }
    SetWindowPos(card, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
}
void fitCard(bool first = false) {
    if (customSize && IsWindowVisible(card)) {
        InvalidateRect(card, nullptr, FALSE);
        return;
    }
    RECT r{};
    GetWindowRect(card, &r);
    bool fixed = pinned && IsWindowVisible(card);
    MONITORINFO mi{};
    mi.cbSize = sizeof mi;
    GetMonitorInfoW(fixed ? MonitorFromWindow(card, MONITOR_DEFAULTTONEAREST)
                          : MonitorFromPoint(anchor, MONITOR_DEFAULTTONEAREST),
                    &mi);
    RECT a = mi.rcWork;
    auto size = desiredSize(a.right - a.left, a.bottom - a.top);
    if (first && !fixed)
        above = anchor.y > a.top + (a.bottom - a.top) * .58;
    int x = fixed ? r.left : anchor.x - int(32 * scale);
    int y = fixed ? r.top : above ? anchor.y - size.cy - int(31 * scale) : anchor.y + int(24 * scale);
    x = clamp<int>(x, a.left, a.right - size.cx);
    y = clamp<int>(y, a.top, a.bottom - size.cy);
    if (first || x != r.left || y != r.top || size.cx != cardWidth || size.cy != cardHeight)
        positionCard(x, y, size.cx, size.cy);
    InvalidateRect(card, nullptr, FALSE);
}
void closeCard() {
    if (state == State::Sending)
        reportState(State::Ready);
    clearViews();
    KillTimer(card, motionTimer);
    KillTimer(card, hintTimer);
    phase = Phase::Answer;
    animate = false;
    copyHint.clear();
    exportHint.clear();
    entered = 0;
    sizing = customSize = false;
    KillTimer(card, 12);
    ++serial;
    ShowWindow(card, SW_HIDE);
    active = {};
    output.clear();
    mathDoc = {};
    rawMath = pendingReply = false;
    pinned = false;
    target.Reset();
}
void paintCard(HWND h) {
    if (!factory || !fonts)
        return;
    if (!target) {
        ComPtr<ID2D1HwndRenderTarget> surface;
        if (FAILED(factory->CreateHwndRenderTarget(
                RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
                                       PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE)),
                HwndRenderTargetProperties(h, SizeU(cardWidth, cardHeight)), &surface))) {

            return;
        }
        target = surface;
    }
    target->SetDpi(96 * scale, 96 * scale);
    float width = cardWidth / scale, height = cardHeight / scale;
    target->BeginDraw();

    target->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    Glass g(target.Get());
    if (!g.pen) {
        target->EndDraw();
        return;
    }
    target->Clear(ColorF(outline));
    g.cel(1.4f, 1.4f, width - 2.8f, height - 2.8f, 14, blue, 0, 2.8f);
    const auto age = GetTickCount64() - entered;
    float dy = h && animate && phase != Phase::Waiting ? rise(age) : 0.f;
    auto halo = hud::now();
    hud::rim(g, 3.4f, 3.4f, width - 6.8f, height - 6.8f, 12, halo);
    hud::portrait(g, 11, 5, 44, halo);
    g.text(speaker(), 64, 6, 126, 16, paper, true);
    const bool footerBrand = width > (phase == Phase::Answer ? 415 : 332);
    g.text(footerBrand ? L"AYANAMI  REI" : L"零语  /  AYANAMI REI", 65, 28, 126, 11, ice, true);
    if (mathAnswer()) {
        if (width > 366)
            hud::rail(g, 175, 20, width - 358, halo);
        g.cel(width - 173, 13, 49, 27, 5, hoverAction == 6 ? 0xffffff : ice, 1.5f);
        g.text(rawMath ? L"排版" : L"源码", width - 173, 18, 49, 13, outline, true, true);
    } else
        hud::rail(g, 175, 20, width - 302, halo);
    g.cel(11, 60 + dy, width - 23, height - 108 - dy, 11, surface, 2.5f, 1.5f);
    g.poly({{27, 61 + dy}, {34, 50 + dy}, {47, 61 + dy}}, surface);
    g.stroke(26, 60 + dy, 34, 50 + dy, outline, 1.6f);
    g.stroke(34, 50 + dy, 47, 60 + dy, outline, 1.6f);
    if (phase == Phase::Waiting) {
        for (int i = 0; i < 3; i++) {
            bool lit = animate && int(age / 180 % 3) == i;
            g.dot(width - 61 + i * 13, 84 - (lit ? 3 : 0), 3.5f, 3.5f, lit ? paper : 0x81abdc);
        }
    }
    ComPtr<ID2D1SolidColorBrush> ink;
    if (FAILED(target->CreateSolidColorBrush(ColorF(paper), &ink))) {
        target->EndDraw();
        return;
    }
    bool highlightPin = pinned || hoverAction == 1;
    g.cel(width - 116, 13, 71, 27, 5, highlightPin ? ice : secondary);
    g.text(pinned ? L"取消固定" : L"固定", width - 116, 18, 71, 13, highlightPin ? outline : paper, true, true);
    if (hoverAction == 2)
        g.box(width - 39, 14, 27, 27, 7, navy);
    g.stroke(width - 30, 23, width - 21, 32, paper, 1.6f);
    g.stroke(width - 21, 23, width - 30, 32, paper, 1.6f);
    target->PushAxisAlignedClip(RectF(20, 65, width - 19, height - 52), D2D1_ANTIALIAS_MODE_ALIASED);
    target->SetTransform(Matrix3x2F::Translation(0, dy));
    float y = bodyHeight(width, ink.Get());
    target->SetTransform(Matrix3x2F::Identity());
    target->PopAxisAlignedClip();
    maxY = max(0.f, y + scrollY - height + 59);
    if (scrollY > maxY && h) {
        scrollY = maxY;
        InvalidateRect(h, nullptr, FALSE);
    }
    if (maxY > 0) {
        float pos = 70 + (height - 149) * scrollY / maxY;
        ink->SetColor(ColorF(ice));
        target->FillRoundedRectangle(RoundedRect(RectF(width - 9, pos, width - 6, pos + 22), 2, 2),
                                     ink.Get());
    }
    if (footerBrand) {
        g.box(16, height - 29, 3, 13, 1, signal);
        g.text(L"零语", 24, height - 32, 70, 12, paper, true);
    }
    g.stroke(width - 15, height - 7, width - 7, height - 15, ice, 1.7f);
    g.stroke(width - 10, height - 6, width - 6, height - 10, ice, 1.6f);
    auto button = [&](float inset, float span, int id, W caption, unsigned color) {
        bool subtle = (color == paper || color == soft) && hoverAction != id;
        g.cel(width - inset, height - 38, span, 29, 7, subtle ? secondary : hoverAction == id ? soft : color, 1.8f, 1.4f);
        g.text(caption, width - inset, height - 33, span, 13, subtle ? paper : outline, true, true);
    };
    if (phase == Phase::Waiting) {
        button(106, 86, 4, canGoBack() ? L"取消追问" : L"取消", soft);
    } else if (phase == Phase::Notice) {
        button(250, 56, 3, L"关闭", paper);
        button(106, 86, 4, canGoBack() ? L"返回上条" : L"截图翻译", ice);
    } else {
        if (canExport()) {
            float inset = exportInset(width);
            button(inset, inset - 258, 8,
                   exportHint.empty() ? (inset >= 320 ? L"导出 MD" : L"MD")
                   : inset >= 312     ? exportHint
                                      : L"✓",
                   exportHint.empty() ? ice : 0xa6f2df);
        }
        button(250, 56, 3, copyHint.empty() ? L"复制" : copyHint, copyHint.empty() ? paper : ice);
        button(186, 72, 5, active.example ? L"讲讲原理" : L"举个例子", soft);
        button(106, 86, 4, active.example || active.deep ? L"看译文" : L"再讲讲", 0xff746d);
    }
    if (FAILED(target->EndDraw()))
        target.Reset();
}
void showAt(POINT point) {
    scrollY = maxY = 0;
    anchor = point;
    if (!pinned || !IsWindowVisible(card)) {
        customSize = false;
        if (!IsWindowVisible(card))
            SetWindowPos(card, HWND_TOPMOST, point.x, point.y, 1, 1, SWP_NOACTIVATE | SWP_NOREDRAW);
        scale = GetDpiForWindow(card) / 96.f;
    }
    fitCard(true);
}
void request(Job j, bool switching = false) {
    mathDoc = {};
    rawMath = false;
    pendingReply = false;
    if (!switching)
        clearViews();
    else if (!savedViews[active.view()].empty()) {
        previousView = active.view();
        viewScroll[previousView] = scrollY;
    }
    if (switching && !savedViews[j.view()].empty()) {
        active = std::move(j);
        output = savedViews[active.view()];
        reportState(State::Ready);
        present(Phase::Answer);
        showAt(active.pt);
        scrollY = viewScroll[active.view()];
        return;
    }
    active = std::move(j);
    reportState(State::Sending,
                active.example ? L"正在举例…"
                : active.deep  ? L"正在解读…"
                               : L"正在翻译…",
                active.path);
    present(Phase::Waiting);
    output = active.example          ? L"让我想个例子。"
             : active.deep           ? L"我在整理思路。"
             : !active.image.empty() ? L"我在看这张图。"
                                     : L"我在读这段话。";
    showAt(active.pt);
    if (running >= 4) {
        output = L"请求较多，请稍后再试。";
        reportState(State::Failed, output, active.path);
        present(Phase::Notice);
        fitCard();
        return;
    }
    Config c = cfg;
    c.apps.clear();
    ++running;
    thread([q = active, c = std::move(c)] {
        try {
            bool ok = false;
            Fault issue;
            auto out = translate(q, c, true, &ok, &issue);
            if (q.id == serial)
                deliver(q.id, std::move(out), true, ok, issue);
        } catch (...) {
            deliver(q.id, L"无法解析回复，请检查模型和接口格式。", true, false, Fault::Service);
        }
        --running;
    }).detach();
}
LRESULT CALLBACK cardProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    float x = GET_X_LPARAM(l) / scale, y = GET_Y_LPARAM(l) / scale, width = cardWidth / scale,
          height = cardHeight / scale;
    bool grip = x >= width - 19 && y >= height - 19;
    switch (m) {
    case WM_SHOWWINDOW:
        hud::schedule(IsWindowVisible(bar), w != 0);
        if (!w) {
            KillTimer(h, motionTimer);
            KillTimer(h, hintTimer);
            copyHint.clear();
            exportHint.clear();
        } else if (entered)
            syncMotion();
        break;
    case WM_TIMER:
        if (w == motionTimer) {
            if (!IsWindowVisible(h) || !animate ||
                (phase != Phase::Waiting && GetTickCount64() - entered >= transitionMs))
                KillTimer(h, motionTimer);
            InvalidateRect(h, nullptr, FALSE);
            return 0;
        }
        if (w == hintTimer) {
            KillTimer(h, hintTimer);
            copyHint.clear();
            exportHint.clear();
            InvalidateRect(h, nullptr, FALSE);
            return 0;
        }
        if (w == 12 && sizing) {
            if (!(GetAsyncKeyState(VK_LBUTTON) & 0x8000)) {
                sizing = false;
                KillTimer(h, 12);
                if (GetCapture() == h)
                    ReleaseCapture();
                return 0;
            }
            POINT p;
            GetCursorPos(&p);
            RECT r;
            GetWindowRect(h, &r);
            MONITORINFO mi{};
            mi.cbSize = sizeof mi;
            GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &mi);
            int nw =
                min<int>(mi.rcWork.right - r.left, max<int>(306 * scale, oldSize.cx + p.x - sizeStart.x));
            int nh =
                min<int>(mi.rcWork.bottom - r.top, max<int>(176 * scale, oldSize.cy + p.y - sizeStart.y));
            if (nw > 0 && nh > 0 && (nw != cardWidth || nh != cardHeight)) {
                scrollY = 0;
                positionCard(r.left, r.top, nw, nh);
                InvalidateRect(h, nullptr, FALSE);
            }
        }
        return 0;
    case WM_LBUTTONUP:
        if (!sizing && GetCapture() == h && footerAction(x, y, width, height) == 8) {
            ReleaseCapture();
            exportMarkdown();
            return 0;
        }
        if (!sizing && GetCapture() == h)
            ReleaseCapture();
        [[fallthrough]];
    case WM_CAPTURECHANGED:
        if (sizing) {
            sizing = false;
            KillTimer(h, 12);
            if (GetCapture() == h)
                ReleaseCapture();
        }
        return 0;
    case WM_RBUTTONUP:
        if (grip) {
            customSize = false;
            scrollY = 0;
            fitCard();
        }
        return 0;
    case WM_SETTINGCHANGE:
        if (IsWindowVisible(h))
            syncMotion();
        [[fallthrough]];
    case WM_DWMCOMPOSITIONCHANGED:

        target.Reset();
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_MOUSEMOVE: {
        if (grip || sizing) {
            SetCursor(LoadCursorW(nullptr, IDC_SIZENWSE));
            return 0;
        }
        TRACKMOUSEEVENT e{sizeof e, TME_LEAVE, h, 0};
        TrackMouseEvent(&e);
        int action = y < 51 ? (x > width - 43    ? 2
                               : x > width - 120 ? 1
                                                 : 0)
                            : footerAction(x, y, width, height);
        if (mathSwitch(x, y, width))
            action = 6;
        if (panMath(x, y, width, height))
            action = 7;
        if (phase == Phase::Waiting && action == 3)
            action = 0;
        if (action)
            SetCursor(LoadCursorW(nullptr, IDC_HAND));
        if (action != hoverAction) {
            hoverAction = action;
            InvalidateRect(h, nullptr, FALSE);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        hoverAction = 0;
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        BeginPaint(h, &ps);
        paintCard(h);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_MOUSEHWHEEL:
    case WM_MOUSEWHEEL: {
        POINT pt{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        ScreenToClient(h, &pt);
        if (m == WM_MOUSEHWHEEL || (GET_KEYSTATE_WPARAM(w) & MK_SHIFT)) {
            float dir = GET_WHEEL_DELTA_WPARAM(w) / 120.f * (m == WM_MOUSEHWHEEL ? 1.f : -1.f);
            if (panMath(pt.x / scale, pt.y / scale, width, height, dir, true))
                InvalidateRect(h, nullptr, FALSE);
            return 0;
        }
        scrollY = clamp(scrollY - GET_WHEEL_DELTA_WPARAM(w) * 0.38f, 0.f, maxY);
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    }
    case WM_LBUTTONDOWN:
        if (mathSwitch(x, y, width)) {
            rawMath = !rawMath;
            scrollY = 0;
            fitCard();
            return 0;
        }
        if (panMath(x, y, width, height, 0, true)) {
            InvalidateRect(h, nullptr, FALSE);
            return 0;
        }
        if (grip) {
            customSize = pinned = sizing = true;
            GetCursorPos(&sizeStart);
            oldSize = {cardWidth, cardHeight};
            SetCapture(h);
            SetTimer(h, 12, 16, nullptr);
            InvalidateRect(h, nullptr, FALSE);
            return 0;
        }
        if (y < 51) {
            if (x > width - 43)
                closeCard();
            else if (x > width - 120) {
                pinned = !pinned;
                if (!pinned) {
                    customSize = false;
                    fitCard();
                }
                InvalidateRect(h, nullptr, FALSE);
            } else {
                pinned = true;
                InvalidateRect(h, nullptr, FALSE);
                SendMessageW(h, WM_NCLBUTTONDOWN, HTCAPTION, 0);
            }
        } else {
            int action = footerAction(x, y, width, height);
            if (action == 4 && phase != Phase::Answer && canGoBack()) {
                Job job = active;
                job.id = ++serial;
                job.deep = previousView == 1;
                job.example = previousView == 2;
                request(std::move(job), true);
                return 0;
            }
            if (action == 4 && phase == Phase::Waiting) {
                closeCard();
                return 0;
            }
            if (phase == Phase::Notice) {
                if (action == 4)
                    PostMessageW(mainWin, WM_HOTKEY, 2, 0);
                if (action == 3)
                    closeCard();
                return 0;
            }
            if (phase != Phase::Answer || !active.id)
                return 0;
            if (action == 8) {
                SetCapture(h);
                return 0;
            }
            if (action == 4 || action == 5) {
                Job job = active;
                job.id = ++serial;
                job.example = action == 5 && !active.example;
                job.deep = action == 5 ? active.example : !active.deep && !active.example;
                request(std::move(job), true);
            } else if (action == 3) {
                copyHint = copyText(output) ? L"已复制" : L"未复制";
                SetTimer(h, hintTimer, 1300, nullptr);
                InvalidateRect(h, nullptr, FALSE);
            }
        }
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
