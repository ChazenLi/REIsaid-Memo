#pragma once
#include "capture.hpp"
#include "discovery.hpp"
#include "connection.hpp"
#include <commdlg.h>
#include "glass.hpp"
void closeCard();
Config draft;
vector<W> paths;
int selected = -1;
HFONT font = nullptr, bold = nullptr;
int unit = 96;
int px(int x) { return MulDiv(x, unit, 96); }
HWND field(int id) { return GetDlgItem(settings, id); }
W get(int id) {
    HWND h = field(id);
    W s(GetWindowTextLengthW(h) + 1, 0);
    GetWindowTextW(h, s.data(), s.size());
    s.resize(wcslen(s.c_str()));
    return trim(s);
}
void setField(int id, const W &s) { SetWindowTextW(field(id), s.c_str()); }
void updateRule() {
    if (selected < 0)
        return;
    draft.apps[paths.at(selected)] = {IsDlgButtonChecked(settings, 20) != BST_CHECKED,
                                      IsDlgButtonChecked(settings, 21) == BST_CHECKED,
                                      IsDlgButtonChecked(settings, 22) == BST_CHECKED};
}
void choose(int index) {
    selected = index;
    if (index < 0)
        return;
    auto r = draft.apps.at(paths.at(index));
    SendMessageW(field(10), CB_SETCURSEL, index, 0);
    CheckDlgButton(settings, 20, !r.enabled);
    CheckDlgButton(settings, 21, r.context);
    CheckDlgButton(settings, 22, r.copy);
    setField(23, paths.at(index));
}
void addPath(W p) {
    if (p.empty() || p == process(mainWin) || find(paths.begin(), paths.end(), p) != paths.end())
        return;
    paths.push_back(p);
    W name = appName(p);
    if (!draft.apps.at(p).enabled)
        name += L"    ·    已排除";
    SendMessageW(field(10), CB_ADDSTRING, 0, (LPARAM)name.c_str());
}
BOOL CALLBACK listApps(HWND h, LPARAM) {
    if (IsWindowVisible(h) && !GetWindow(h, GW_OWNER) && GetWindowTextLengthW(h) > 0) {
        auto p = process(h);
        if (!p.empty() && p != process(mainWin))
            draft.apps.try_emplace(p);
    }
    return TRUE;
}
void refreshApps() {
    W previous = selected >= 0 ? paths.at(selected) : L"";
    updateRule();
    paths.clear();
    selected = -1;
    SendMessageW(field(10), CB_RESETCONTENT, 0, 0);
    discover(draft);
    EnumWindows(listApps, 0);
    vector<W> sorted;
    for (auto &[p, r] : draft.apps) {
        if (!r.enabled || GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES)
            sorted.push_back(p);
    }
    stable_sort(sorted.begin(), sorted.end(), [](const W &a, const W &b) { return rankApp(a) < rankApp(b); });
    for (auto &p : sorted)
        addPath(p);
    if (!paths.empty()) {
        auto it = find(paths.begin(), paths.end(), previous);
        if (it == paths.end())
            it = find_if(paths.begin(), paths.end(), [](auto &p) { return !draft.apps.at(p).enabled; });
        choose(it == paths.end() ? 0 : int(it - paths.begin()));
    }
}
void editSettings() {
    if (IsWindowVisible(settings)) {
        SetForegroundWindow(settings);
        return;
    }
    draft = cfg;
    selected = -1;
    paths.clear();
    setField(1, cfg.url);
    setField(2, cfg.key);
    setField(3, cfg.model);
    setField(4, cfg.vision);
    refreshApps();
    ShowWindow(settings, SW_RESTORE);
    SetForegroundWindow(settings);
    SetFocus(field(1));
}
void quitSettings() {
    ShowWindow(settings, SW_HIDE);
    setField(2, L"");
    draft = {};
    selected = -1;
}
#include "panel.hpp"
void controls(HWND h) {
    unit = GetDpiForWindow(h);
    auto make = [](int size, int weight) {
        return CreateFontW(-px(size), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0,
                           L"Microsoft YaHei UI");
    };
    font = make(14, 400);
    bold = make(18, 600);
    auto box = [&](const wchar_t *cls, const wchar_t *label, int id, int x, int y, int w, int height,
                   DWORD style = 0, bool heading = false) {
        HWND child = CreateWindowExW(0, cls, label, WS_CHILD | WS_VISIBLE | style, px(x), px(y), px(w),
                                     px(height), h, (HMENU)(INT_PTR)id, GetModuleHandleW(nullptr), nullptr);
        SendMessageW(child, WM_SETFONT, (WPARAM)(heading ? bold : font), TRUE);
        if (id == 10 || id == 11 || id == 12 || id == 41 || (id >= 20 && id <= 22) || id == 30 || id == 31)
            SetWindowSubclass(child, skin, id, 0);
    };
    for (int i = 0; i < 4; i++)
        box(L"EDIT", L"", 1 + i, 131, 115 + i * 36, 391, 20,
            ES_AUTOHSCROLL | WS_TABSTOP | (i == 1 ? ES_PASSWORD : 0));
    box(L"STATIC", L"填写接口后可检测连接", 40, 35, 261, 382, 22, SS_ENDELLIPSIS);
    box(L"BUTTON", L"检测连接", 41, 426, 254, 107, 32, WS_TABSTOP);
    box(L"COMBOBOX", L"", 10, 34, 352, 294, 310, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP);
    SendMessageW(field(10), CB_SETITEMHEIGHT, -1, px(26));
    RECT combo{};
    GetClientRect(field(10), &combo);
    SetWindowPos(field(10), nullptr, px(34), px(351) + (px(33) - combo.bottom + combo.top) / 2, 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER);
    box(L"BUTTON", L"重新检测", 12, 337, 351, 94, 33, WS_TABSTOP);
    box(L"BUTTON", L"其他程序", 11, 438, 351, 95, 33, WS_TABSTOP);
    box(L"STATIC", L"", 23, 36, 391, 495, 22, SS_PATHELLIPSIS);
    box(L"BUTTON", L"排除此应用", 20, 34, 425, 158, 28, BS_AUTOCHECKBOX | WS_TABSTOP);
    box(L"BUTTON", L"附带所在句", 21, 212, 425, 145, 28, BS_AUTOCHECKBOX | WS_TABSTOP);
    box(L"BUTTON", L"允许模拟复制", 22, 380, 425, 154, 28, BS_AUTOCHECKBOX | WS_TABSTOP);
    box(L"BUTTON", L"取消", 31, 332, 569, 91, 36, WS_TABSTOP);
    box(L"BUTTON", L"保存设置", 30, 432, 569, 112, 36, BS_DEFPUSHBUTTON | WS_TABSTOP);
    RECT rc{0, 0, px(568), px(618)};
    AdjustWindowRectExForDpi(&rc, GetWindowLongW(h, GWL_STYLE), FALSE, 0, unit);
    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    int w = rc.right - rc.left, height = rc.bottom - rc.top;
    SetWindowPos(h, nullptr, (work.right + work.left - w) / 2, max(0L, (work.bottom + work.top - height) / 2),
                 w, height, SWP_NOZORDER);
}
LRESULT CALLBACK settingsProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case connectionMessage: {
        unique_ptr<W> result((W *)l);
        if (w == checkId)
            setField(40, *result);
        return 0;
    }
    case WM_CREATE:
        controls(h);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        auto dc = BeginPaint(h, &ps);
        panel(dc, h);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_PRINTCLIENT:
        panel((HDC)w, h);
        return 0;
    case WM_CTLCOLOREDIT: {
        auto dc = (HDC)w;
        SetTextColor(dc, RGB(9, 25, 54));
        SetBkColor(dc, RGB(255, 255, 255));
        return (LRESULT)GetStockObject(WHITE_BRUSH);
    }
    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)w;
        SetTextColor(dc, RGB(16, 46, 102));
        SetBkColor(dc, RGB(242, 248, 255));
        SetDCBrushColor(dc, RGB(242, 248, 255));
        return (LRESULT)GetStockObject(DC_BRUSH);
    }
    case WM_CLOSE:
        quitSettings();
        return 0;
    case WM_COMMAND: {
        int id = LOWORD(w);
        if (id >= 1 && id <= 4 && (HIWORD(w) == EN_SETFOCUS || HIWORD(w) == EN_KILLFOCUS))
            InvalidateRect(h, nullptr, FALSE);
        if (id == 12)
            refreshApps();
        if (id == 41) {
            Config test;
            test.url = get(1);
            test.key = get(2);
            test.model = get(3);
            test.vision = get(4);
            ping(std::move(test));
        }
        if (id == 20 && selected >= 0 && HIWORD(w) == BN_CLICKED) {
            updateRule();
            auto &p = paths.at(selected);
            W s = appName(p) + (!draft.apps.at(p).enabled ? L"    ·    已排除" : L"");
            SendMessageW(field(10), CB_DELETESTRING, selected, 0);
            SendMessageW(field(10), CB_INSERTSTRING, selected, (LPARAM)s.c_str());
            SendMessageW(field(10), CB_SETCURSEL, selected, 0);
        }
        if (id == 10 && HIWORD(w) == CBN_SELCHANGE) {
            updateRule();
            choose(SendMessageW(field(10), CB_GETCURSEL, 0, 0));
        }
        if (id == 31 || (id == IDCANCEL && l == 0))
            quitSettings();
        if (id == 11) {
            wchar_t p[2048]{};
            OPENFILENAMEW of{};
            of.lStructSize = sizeof of;
            of.hwndOwner = h;
            of.lpstrFilter = L"Windows 应用\0*.exe\0\0";
            of.lpstrFile = p;
            of.nMaxFile = 2048;
            of.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
            if (GetOpenFileNameW(&of)) {
                updateRule();
                W path = lower(p);
                if (path == process(mainWin))
                    return 0;
                draft.apps.try_emplace(path);
                addPath(path);
                choose(find(paths.begin(), paths.end(), path) - paths.begin());
            }
        }
        if (id == 30) {
            updateRule();
            draft.url = baseURL(get(1));
            draft.key = get(2);
            draft.model = get(3);
            draft.vision = get(4);
            if (draft.model.empty() || draft.url.empty()) {
                MessageBoxW(h, L"请填写接口地址与文字模型。", L"零语", MB_OK);
                return 0;
            }
            try {
                save(draft);
                cfg = draft;
                ping(cfg);
                quitSettings();
                closeCard();
            } catch (...) {
                MessageBoxW(h, L"无法保存配置，请检查用户目录权限。", L"零语", MB_ICONERROR);
            }
        }
        return 0;
    }
    }
    return DefWindowProcW(h, m, w, l);
}
