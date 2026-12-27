#pragma once
#include <cmath>

HWND bar;
enum class State { Ready, Reading, Failed, Sending, Done, Skipped };
State state = State::Ready;
Fault fault = Fault::None;
W detail, lastPath;
bool motionAllowed() {
    BOOL on = TRUE;
    return cfg.motion && SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &on, 0) && on;
}
namespace hud {
constexpr UINT_PTR timer = 31;
constexpr float turn = 6.2831853f;
ULONGLONG started = 0;
bool motion = false;
unsigned lifetime(State s, Fault f) {
    if (s == State::Failed)
        return f == Fault::Local ? 2600 : 5200;
    return s == State::Done ? 900 : 0;
}
bool active(State s) { return s == State::Reading || s == State::Sending; }
const wchar_t *reason(Fault f) {
    switch (f) {
    case Fault::Network:
        return L"连接失败或超时 · 请重试";
    case Fault::Limited:
        return L"请求受限 · 请检查额度或稍后重试";
    case Fault::Access:
        return L"请检查接口配置与模型授权";
    default:
        return L"模型响应异常 · 请查看译窗";
    }
}
void schedule(bool barVisible = IsWindowVisible(bar), bool cardVisible = IsWindowVisible(card)) {
    if (!bar)
        return;
    KillTimer(bar, timer);
    motion = motionAllowed();
    auto duration = lifetime(state, fault);
    if (motion && ((barVisible || cardVisible) && (duration || active(state))))
        SetTimer(bar, timer, 50, nullptr);
    else if (duration) {
        auto age = GetTickCount64() - started;
        SetTimer(bar, timer, age >= duration ? 1 : duration - (UINT)age, nullptr);
    }
}
unsigned mix(unsigned a, unsigned b, float t) {
    auto channel = [&](int shift) {
        float x = (a >> shift) & 255, y = (b >> shift) & 255;
        return unsigned(x + (y - x) * t + .5f) << shift;
    };
    return channel(16) | channel(8) | channel(0);
}
struct Frame {
    unsigned dark = 0x327ed8, light = ice, marks[3] = {ice, ice, signal};
    int cuts = 0;
    float angle = -.95f, width = 2.35f, sweep = 0, strength = 0;
};
float smooth(float n) {
    n = clamp(n, 0.f, 1.f);
    return n * n * (3 - 2 * n);
}
Frame sample(State s, Fault f, ULONGLONG ms, bool moving) {
    Frame out;
    if (s == State::Ready || s == State::Skipped)
        return out;
    unsigned dark = 0x0060d5, light = 0x66edff;
    int period = 1700, lit = 3;
    out.cuts = 3;
    if (s == State::Done) {
        dark = 0x008ea2;
        light = 0x80ffe3;
        out.cuts = 0;
    } else if (s == State::Failed) {
        switch (f) {
        case Fault::Local:
            dark = 0xa54810;
            light = 0xffcb60;
            out.cuts = 2;
            period = 1800;
            lit = 1;
            break;
        case Fault::Network:
            dark = 0x970d33;
            light = 0xff704d;
            out.cuts = 2;
            period = 1480;
            lit = 1;
            break;
        case Fault::Limited:
            dark = 0xa40f2c;
            light = 0xff5030;
            out.cuts = 3;
            period = 1200;
            lit = 2;
            break;
        case Fault::Access:
            dark = 0x8e0327;
            light = 0xff2548;
            out.cuts = 6;
            period = 940;
            break;
        default:
            dark = 0xa60c42;
            light = 0xff516c;
            out.cuts = 4;
            period = 1620;
            break;
        }
    }
    auto duration = lifetime(s, f);
    float envelope = 1;
    if (moving) {
        envelope = smooth(float(ms) / (s == State::Failed ? 320 : 160));
        if (duration)
            envelope *= smooth((float(duration) - float(ms)) / 420.f);
        if (s == State::Reading)
            envelope = smooth((float(ms) - 140) / 200.f);
    }
    if (envelope == 0)
        return {};
    float phase = moving ? float(ms % period) / period : .36f;
    float pulse = .5f - .5f * cosf(turn * phase);
    out.strength = envelope;
    out.sweep = phase;
    out.angle += active(s) ? turn * phase : .65f * pulse;
    out.width += envelope * (.6f + 1.25f * pulse);
    out.dark = mix(out.dark, mix(dark, light, .38f * pulse), envelope);
    out.light = mix(out.light, mix(light, 0xffffff, .44f * pulse), envelope);
    for (int i = 0; i < 3; i++) {
        float wave = .5f - .5f * cosf(turn * (phase - i * .16f));
        unsigned color = i >= lit ? 0x123064 : mix(dark, light, .42f + .58f * wave);
        if (s == State::Done)
            color = light;
        out.marks[i] = mix(out.marks[i], color, envelope);
    }
    return out;
}
Frame now() { return sample(state, fault, GetTickCount64() - started, motion); }
void rail(Glass &g, float x, float y, float len, const Frame &a) {
    if (len < 22)
        return;
    if (!a.strength) {
        g.rail(x, y, len);
        return;
    }
    float span = len - 21;
    g.stroke(x, y + 6, x + span, y + 6, mix(0x78bbf2, a.dark, a.strength), 1.2f);
    float edge = (span + 16) * a.sweep;
    g.stroke(x + max(0.f, edge - 16), y + 6, x + min(span, edge), y + 6, a.light, 2);
    for (int i = 0; i < 3; i++) {
        float p = x + span + 7 * i;
        g.poly({{p, y + 12}, {p + 4, y}, {p + 9, y}, {p + 5, y + 12}}, a.marks[i]);
    }
}
void rim(Glass &g, float x, float y, float w, float h, float radius, const Frame &a) {
    auto edge = RoundedRect(RectF(x, y, x + w, y + h), radius, radius);
    auto base = mix(0x417ac4, a.dark, a.strength);
    auto top = mix(0x639eda, a.light, a.strength);
    D2D1_GRADIENT_STOP stops[] = {{0, ColorF(base)}, {.5f, ColorF(top)}, {1, ColorF(base)}};
    ComPtr<ID2D1GradientStopCollection> colors;
    ComPtr<ID2D1LinearGradientBrush> glow;
    if (FAILED(g.d->CreateGradientStopCollection(stops, 3, &colors)))
        return;
    auto gradient = LinearGradientBrushProperties(Point2F(x, y), Point2F(x + w, y + h * .45f));
    if (FAILED(g.d->CreateLinearGradientBrush(gradient, colors.Get(), &glow)))
        return;
    g.d->DrawRoundedRectangle(edge, glow.Get(), .85f + (a.width - 2.35f) * .66f);
}
// Only the instrument ring moves. The portrait and the window hit area stay fixed.
void ring(Glass &g, float cx, float cy, const Frame &a, bool hot = false, float k = 1.f) {
    auto radial = [&](float phi, float r) { return Point2F(cx + cosf(phi) * r * k, cy + sinf(phi) * r * k); };
    unsigned shine = hot ? mix(a.light, 0xffffff, .5f) : a.light;
    D2D1_GRADIENT_STOP stops[] = {{0, ColorF(a.dark)},
                                  {.54f, ColorF(mix(a.dark, a.light, .68f))},
                                  {.86f, ColorF(shine)},
                                  {1, ColorF(a.light)}};
    ComPtr<ID2D1GradientStopCollection> colors;
    ComPtr<ID2D1LinearGradientBrush> glow;
    auto axis = LinearGradientBrushProperties(radial(a.angle, -29), radial(a.angle, 29));
    if (SUCCEEDED(g.d->CreateGradientStopCollection(stops, 4, &colors)))
        g.d->CreateLinearGradientBrush(axis, colors.Get(), &glow);
    auto circle = Ellipse(Point2F(cx, cy), 27.35f * k, 27.35f * k);
    g.pen->SetColor(ColorF(a.light));
    g.d->DrawEllipse(circle, glow ? static_cast<ID2D1Brush *>(glow.Get()) : g.pen.Get(), a.width * k);
    for (int i = 0; i < a.cuts; i++) {
        float angle = turn * i / a.cuts - .52f;
        auto p = radial(angle, 25.1f), q = radial(angle + .075f, 29.8f);
        g.stroke(p.x, p.y, q.x, q.y, outline, 3.2f * a.strength * k);
    }
}
void portrait(Glass &g, float x, float y, float size, const Frame &a, bool hot = false, int index = cfg.portrait) {
    float k = size / 60.f;
    float cx = x + size * .5f, cy = y + size * .5f;
    g.dot(cx, cy, size * .5f, size * .5f, outline);
    g.logo(x + 2 * k, y + 2 * k, 56 * k, false, outline, index);
    ring(g, cx, cy, a, hot, k);
}
} // namespace hud
void syncTray(State next);
void reportState(State next, W msg = {}, W path = {}, Fault type = Fault::None) {
    state = next;
    syncTray(next);
    fault = next == State::Failed ? (type == Fault::None ? Fault::Local : type) : Fault::None;
    detail = std::move(msg);
    lastPath = std::move(path);
    hud::started = GetTickCount64();
    hud::schedule();
    SetPropW(bar, L"REIsaid.Global", (HANDLE)(INT_PTR)(cfg.automatic ? 1 : 2));
    SetPropW(bar, L"REIsaid.State", (HANDLE)(INT_PTR)state);
    SetPropW(bar, L"REIsaid.Fault", (HANDLE)(INT_PTR)fault);
    InvalidateRect(bar, nullptr, FALSE);
    if (IsWindowVisible(card))
        InvalidateRect(card, nullptr, FALSE);
}
void tickHud() {
    auto duration = hud::lifetime(state, fault);
    if (duration && GetTickCount64() - hud::started >= duration) {
        reportState(State::Ready);
        return;
    }
    if (!hud::motion || (!duration && !hud::active(state)))
        return;
    if (IsWindowVisible(bar))
        InvalidateRect(bar, nullptr, FALSE);
    if (IsWindowVisible(card))
        InvalidateRect(card, nullptr, FALSE);
}
