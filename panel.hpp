#pragma once
#include <commctrl.h>
void panel(HDC dc, HWND h) {
    RECT r;
    GetClientRect(h, &r);
    glassDC(dc, r, unit, [](Glass &g) {
        g.wash(538, 455, false);
        g.logo(17, 7, 48);
        g.text(appPage ? L"应用例外" : L"模型设置", 76, 15, 170, 20, paper, true);
        g.text(L"零语  /  00", 430, 21, 92, 14, paper, true);
        g.cel(16, 64, 506, 324, 12, surface, 3, 1.5f);
        constexpr unsigned muted = hint;
        auto label = [&g](const wchar_t *s, int y) { g.text(s, 33, y, 78, 14, paper, true); };
        if (appPage) {
            g.text(L"全局划词无需登记应用。以下选项只影响所选程序。", 33, 87, 470, 14, paper, true);
            g.stroke(33, 263, 505, 263, border);
            g.text(L"排除后不再自动发送选文，仍可用 Alt + Q 手动翻译。", 33, 278, 470, 13, muted);
            g.text(L"附带所在句会发送更多原文。模拟复制可能影响剪贴板历史。", 33, 309, 470, 13, muted);
            g.text(L"同一浏览器的所有标签页共用一条例外规则。", 33, 340, 470, 13, muted);
            return;
        }
        label(L"接口地址", 94);
        label(L"API 密钥", 136);
        for (int i = 0; i < 2; ++i)
            g.box(110, 89 + i * 42, 294, 32, 7, well, 1, GetFocus() == field(1+i) ? ice : border);
        label(L"文字模型", 211);
        label(L"视觉模型", 253);
        g.stroke(33, 296, 505, 296, border);
        label(L"翻译推理", 318);
        g.text(L"追问推理", 278, 318, 78, 14, paper, true);
        g.text(L"默认不指定推理强度。解读与举例使用追问档位。", 33, 355, 478, 13, muted);
        g.text(L"选文、截图发往所填接口", 132, 413, 183, 12, paper);
    });
}
LRESULT CALLBACK skin(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR) {
    if (m == WM_MOUSEMOVE && !GetPropW(h, L"over")) {
        TRACKMOUSEEVENT e{sizeof e, TME_LEAVE, h, 0};
        TrackMouseEvent(&e);
        SetPropW(h, L"over", (HANDLE)1);
        InvalidateRect(h, nullptr, FALSE);
    }
    if (m == WM_MOUSELEAVE) {
        RemovePropW(h, L"over");
        InvalidateRect(h, nullptr, FALSE);
    }
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_PAINT || m == WM_PRINT || m == WM_PRINTCLIENT) {
        RECT rc;
        GetClientRect(h, &rc);
        PAINTSTRUCT ps{};
        auto dc = m == WM_PAINT ? BeginPaint(h, &ps) : (HDC)w;
        glassDC(dc, rc, unit, [&](Glass &g) {
            bool hover = GetPropW(h, L"over"), focus = GetFocus() == h;
            float a = rc.right * 96.f / unit, b = rc.bottom * 96.f / unit;
            g.d->Clear(ColorF(id == 30 || id == 31 || id == 43 ? navy : surface));
            W title = get(id);
            if (id >= 20 && id <= 22) {
                bool on = SendMessageW(h, BM_GETCHECK, 0, 0) == BST_CHECKED;
                g.box(1, 5, 32, 18, 9, on ? blue : border, 1, focus || hover ? ice : 0);
                g.box(on ? 17 : 4, 8, 12, 12, 6, on ? ice : soft);
                g.text(title, 41, 4, a - 41, 13, paper);
            } else if (id == 10 || (id >= 3 && id <= 6)) {
                bool editable = id == 3 || id == 4;
                g.box(1, 1, a - 2, b - 2, 7, well, 1, focus || hover || IsChild(h, GetFocus()) ? ice : border);
                if (!editable || m != WM_PAINT)
                    g.text(title, 10, (b - 20) / 2, a - 34, 14, paper);
                g.stroke(a - 20, b / 2 - 2, a - 15, b / 2 + 3, ice, 1.5f);
                g.stroke(a - 15, b / 2 + 3, a - 10, b / 2 - 2, ice, 1.5f);
            } else {
                bool primary = id == 30;
                bool down = SendMessageW(h, BM_GETSTATE, 0, 0) & BST_PUSHED;
                g.box(1, 1, a - 2, b - 2, 8, primary ? (down ? 0x8e2030 : hover ? 0xdb3746 : 0xc52736)
                                                    : (down ? navy : hover ? blue : secondary),
                      1, focus ? ice : primary ? outline : border);
                g.text(title, 0, (b - 20) / 2, a, 14, !IsWindowEnabled(h) ? hint : paper, true, true);
            }
        });
        if (m == WM_PAINT) EndPaint(h, &ps);
        return 0;
    }
    auto res = DefSubclassProc(h, m, w, l);
    if (m == BM_SETCHECK || m == CB_SETCURSEL || m == WM_SETFOCUS || m == WM_KILLFOCUS || m == WM_LBUTTONUP ||
        m == WM_LBUTTONDOWN || m == WM_KEYUP || m == WM_KEYDOWN || m == WM_ENABLE || m == WM_SETTEXT)
        InvalidateRect(h, nullptr, FALSE);
    return res;
}
