#pragma once
#include <commctrl.h>
void panel(HDC dc, HWND h) {
    RECT r;
    GetClientRect(h, &r);
    glassDC(dc, r, unit, [](Glass &g) {
        g.wash(568, 618, false);
        g.logo(17, 6, 52);
        g.text(L"零语", 78, 16, 60, 21, paper, true);
        g.text(L"REIsaid   /   00", 139, 22, 122, 13, ice, true);
        g.text(L"阅读与翻译设置", 438, 23, 110, 13, paper);
        g.cel(17, 65, 534, 231, 9, paper, 4, 2);
        g.text(L"翻译引擎", 34, 77, 128, 16, outline, true);
        g.text(L"OpenAI 兼容接口  ·  文字与截图共用密钥", 245, 80, 292, 12, 0x475e81);
        const wchar_t *fields[] = {L"接口地址", L"API 密钥", L"文字模型", L"视觉模型"};
        for (int i = 0; i < 4; i++) {
            int y = 110 + i * 36;
            g.text(fields[i], 35, y + 4, 87, 14, outline);
            g.box(121, y, 411, 29, 8, 0xffffff, 1, GetFocus() == field(1 + i) ? blue : 0xb9cce3);
        }
        g.cel(17, 308, 534, 161, 9, paper, 4, 2);
        g.text(L"应用例外与取词", 34, 319, 160, 16, outline, true);
        g.text(L"默认全局开启，以下仅调整所选应用", 310, 322, 230, 12, 0x475e81);
        g.text(L"选文和启用的上下文会发送至接口。截图发送框选区域，整图发送全图。", 26, 478, 520, 13, paper);
        int x = 26;
        const wchar_t *keys[] = {L"Alt + Q", L"Alt + S", L"Alt + P", L"Alt + X"};
        const wchar_t *actions[] = {L"翻译选区", L"截图", L"暂停全局划词", L"关闭译窗"};
        for (int i = 0; i < 4; i++) {
            g.cel(x, 515, 53, 24, 4, ice, 2, 1.5f);
            g.text(keys[i], x, 518, 53, 12, outline, true, true);
            g.text(actions[i], x + 61, 517, 90, 13, paper);
            x += i == 1 ? 110 : i == 2 ? 161 : 132;
        }
        g.stroke(26, 554, 542, 554, 0x4876b1);
        g.text(L"双击托盘图标可重新打开设置", 26, 577, 270, 13, paper);
    });
}
LRESULT CALLBACK skin(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR) {
    if (m == WM_MOUSEMOVE) {
        TRACKMOUSEEVENT e{sizeof e, TME_LEAVE, h, 0};
        TrackMouseEvent(&e);
        if (!GetPropW(h, L"over")) {
            SetPropW(h, L"over", (HANDLE)1);
            InvalidateRect(h, nullptr, FALSE);
        }
    }
    if (m == WM_MOUSELEAVE) {
        RemovePropW(h, L"over");
        InvalidateRect(h, nullptr, FALSE);
    }
    if (m == WM_ERASEBKGND)
        return 1;
    if (m == WM_PAINT || m == WM_PRINT || m == WM_PRINTCLIENT) {
        RECT rc;
        GetClientRect(h, &rc);
        PAINTSTRUCT ps{};
        auto dc = m == WM_PAINT ? BeginPaint(h, &ps) : (HDC)w;
        glassDC(dc, rc, unit, [&](Glass &g) {
            bool hover = GetPropW(h, L"over"), focus = GetFocus() == h;
            bool tick = id >= 20 && id <= 22;
            float a = rc.right * 96.f / unit, b = rc.bottom * 96.f / unit;
            g.d->Clear(ColorF(id >= 30 && id <= 31 ? navy : paper));
            W title = get(id);
            if (tick) {
                bool on = SendMessageW(h, BM_GETCHECK, 0, 0) == BST_CHECKED;
                g.box(1, 5, 32, 18, 9, on ? blue : 0xb0c1d5, 1, focus || hover ? outline : 0);
                g.box(on ? 17 : 4, 8, 12, 12, 6, 0xffffff);
                g.text(title, 41, 4, a - 41, 13, outline);
            } else if (id == 10) {
                g.box(1, 1, a - 2, b - 2, 8, 0xffffff, 1, focus || hover ? blue : 0xb9cce3);
                g.text(title, 11, (b - 20) / 2, a - 40, 14, outline, true);
                g.stroke(a - 22, b / 2 - 2, a - 17, b / 2 + 3, blue, 1.5f);
                g.stroke(a - 17, b / 2 + 3, a - 12, b / 2 - 2, blue, 1.5f);
            } else {
                bool primary = id == 30;
                bool down = SendMessageW(h, BM_GETSTATE, 0, 0) & BST_PUSHED;
                g.box(1, 1, a - 2, b - 2, 9,
                      primary ? (down    ? 0x8e2030
                                 : hover ? 0xc02d37
                                         : 0xc52736)
                              : (down    ? ice
                                 : hover ? soft
                                         : 0xe2efff),
                      1,
                      focus     ? blue
                      : primary ? outline
                                : 0xb9cce3);
                g.text(title, 0, (b - 20) / 2, a, 14, primary ? 0xffffff : navy, true, true);
            }
        });
        if (m == WM_PAINT)
            EndPaint(h, &ps);
        return 0;
    }
    auto res = DefSubclassProc(h, m, w, l);
    if (m == BM_SETCHECK || m == CB_SETCURSEL || m == WM_SETFOCUS || m == WM_KILLFOCUS || m == WM_LBUTTONUP ||
        m == WM_LBUTTONDOWN || m == WM_KEYUP || m == WM_KEYDOWN)
        InvalidateRect(h, nullptr, FALSE);
    return res;
}
