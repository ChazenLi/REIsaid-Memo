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
bool appPage = false, appsLoaded = false;
void showPage(bool apps) {
    appPage = apps;
    if (apps && !appsLoaded) {
        refreshApps();
        appsLoaded = true;
    }
    for (int id : {1, 2, 3, 4, 5, 6, 40, 41, 42}) ShowWindow(field(id), apps ? SW_HIDE : SW_SHOWNA);
    for (int id : {10, 11, 12, 20, 21, 22, 23}) ShowWindow(field(id), apps ? SW_SHOWNA : SW_HIDE);
    setField(43, apps ? L"返回模型" : L"应用例外");
    InvalidateRect(settings, nullptr, FALSE);
}
void fillModels(const vector<W> &ids) {
    for (int id : {3, 4}) {
        HWND combo = field(id);
        W current = get(id);
        SendMessageW(combo, WM_SETREDRAW, FALSE, 0);
        SendMessageW(combo, CB_RESETCONTENT, 0, 0);
        for (const W &model : ids) SendMessageW(combo, CB_ADDSTRING, 0, (LPARAM)model.c_str());
        setField(id, current);
        SendMessageW(combo, WM_SETREDRAW, TRUE, 0);
        if (appPage) ShowWindow(combo, SW_HIDE);
        InvalidateRect(combo, nullptr, TRUE);
    }
}
void invalidateModels() {
    ++checkId;
    if (SendMessageW(field(3), CB_GETCOUNT, 0, 0) > 0) fillModels({});
    EnableWindow(field(41), TRUE);
    setField(40, L"可获取模型列表，也可直接填写模型 ID");
}
void editSettings() {
    if (IsWindowVisible(settings)) {
        SetForegroundWindow(settings);
        return;
    }
    draft = cfg;
    selected = -1;
    paths.clear();
    appsLoaded = false;
    showPage(false);
    invalidateModels();
    setField(1, cfg.url);
    setField(2, cfg.key);
    setField(3, cfg.model);
    setField(4, cfg.vision);
    SendMessageW(field(5), CB_SETCURSEL, cfg.effort, 0);
    SendMessageW(field(6), CB_SETCURSEL, cfg.deepEffort, 0);
    ShowWindow(settings, SW_RESTORE);
    SetForegroundWindow(settings);
    SetFocus(field(1));
}
void quitSettings() {
    ShowWindow(settings, SW_HIDE);
    ++checkId;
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
        if (id == 10 || id == 11 || id == 12 || (id >= 3 && id <= 6) || (id >= 41 && id <= 43) ||
            (id >= 20 && id <= 22) || id == 30 || id == 31)
            SetWindowSubclass(child, skin, id, 0);
    };
    box(L"EDIT", L"", 1, 120, 95, 273, 21, ES_AUTOHSCROLL | WS_TABSTOP);
    box(L"BUTTON", L"预设地址", 42, 413, 89, 92, 33, WS_TABSTOP);
    box(L"EDIT", L"", 2, 120, 137, 273, 21, ES_AUTOHSCROLL | WS_TABSTOP | ES_PASSWORD);
    box(L"BUTTON", L"获取模型", 41, 413, 131, 92, 33, WS_TABSTOP);
    box(L"STATIC", L"可获取模型列表，也可直接填写模型 ID", 40, 112, 172, 393, 22, SS_ENDELLIPSIS);
    for (int id : {3, 4}) {
        box(L"COMBOBOX", L"", id, 110, 207 + (id-3)*42, 395, 252,
            CBS_DROPDOWN | CBS_AUTOHSCROLL | WS_VSCROLL | WS_TABSTOP | WS_CLIPCHILDREN);
        SendMessageW(GetDlgItem(h,id), CB_SETITEMHEIGHT, -1, px(26));
        COMBOBOXINFO info{};
        info.cbSize = sizeof info;
        if (GetComboBoxInfo(GetDlgItem(h,id), &info)) {
            SendMessageW(info.hwndItem, EM_SETMARGINS, EC_LEFTMARGIN, MAKELPARAM(px(7),0));
            SendMessageW(info.hwndItem, EM_SETCUEBANNER, FALSE,
                         (LPARAM)(id == 3 ? L"选择或填写模型 ID" : L"留空沿用文字模型，需支持图片"));
        }
    }
    for (int id : {5, 6}) {
        box(L"COMBOBOX", L"", id, id == 5 ? 110 : 354, 313, 151, 232, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP);
        HWND combo = GetDlgItem(h,id);
        SendMessageW(combo, CB_SETITEMHEIGHT, -1, px(25));
        for (auto name : effortNames) SendMessageW(combo, CB_ADDSTRING, 0, (LPARAM)name);
        SendMessageW(combo, CB_SETCURSEL, 0, 0);
    }
    box(L"COMBOBOX", L"", 10, 32, 127, 275, 250, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP);
    SendMessageW(GetDlgItem(h,10), CB_SETITEMHEIGHT, -1, px(26));
    box(L"BUTTON", L"重新检测", 12, 315, 127, 92, 33, WS_TABSTOP);
    box(L"BUTTON", L"其他程序", 11, 411, 127, 94, 33, WS_TABSTOP);
    box(L"STATIC", L"", 23, 34, 172, 470, 22, SS_PATHELLIPSIS);
    box(L"BUTTON", L"排除此应用", 20, 32, 215, 157, 28, BS_AUTOCHECKBOX | WS_TABSTOP);
    box(L"BUTTON", L"附带所在句", 21, 192, 215, 145, 28, BS_AUTOCHECKBOX | WS_TABSTOP);
    box(L"BUTTON", L"允许模拟复制", 22, 348, 215, 157, 28, BS_AUTOCHECKBOX | WS_TABSTOP);
    for (int id : {10,11,12,20,21,22,23}) ShowWindow(GetDlgItem(h,id), SW_HIDE);
    box(L"BUTTON", L"应用例外", 43, 20, 405, 99, 35, WS_TABSTOP);
    box(L"BUTTON", L"取消", 31, 318, 405, 83, 35, WS_TABSTOP);
    box(L"BUTTON", L"保存设置", 30, 409, 405, 109, 35, BS_DEFPUSHBUTTON | WS_TABSTOP);
    RECT rc{0, 0, px(538), px(455)};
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
        unique_ptr<ModelList> result((ModelList *)l);
        if (w == checkId) {
            fillModels(result->ids);
            setField(40, result->label);
            EnableWindow(field(41), TRUE);
        }
        return 0;
    }
    case WM_CREATE: {
        BOOL dark = TRUE;
        DwmSetWindowAttribute(h, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof dark);
        controls(h);
        return 0;
    }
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
    case WM_CTLCOLORLISTBOX:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)w;
        bool label = m == WM_CTLCOLORSTATIC && (HWND(l) == field(40) || HWND(l) == field(23));
        auto rgb = [](unsigned c) { return RGB(c >> 16, (c >> 8) & 255, c & 255); };
        COLORREF bg = rgb(label ? surface : well);
        SetTextColor(dc, rgb(label ? hint : paper));
        SetBkColor(dc, bg);
        SetDCBrushColor(dc, bg);
        return (LRESULT)GetStockObject(DC_BRUSH);
    }
    case WM_CLOSE:
        quitSettings();
        return 0;
    case WM_COMMAND: {
        int id = LOWORD(w);
        if (id >= 1 && id <= 4 && (HIWORD(w) == EN_SETFOCUS || HIWORD(w) == EN_KILLFOCUS))
            InvalidateRect(h, nullptr, FALSE);
        if ((id == 1 || id == 2) && HIWORD(w) == EN_CHANGE && settings) invalidateModels();
        if ((id == 5 || id == 6) && HIWORD(w) == CBN_SELCHANGE)
            InvalidateRect(field(id), nullptr, FALSE);
        if (id == 43) {
            showPage(!appPage);
            SetFocus(field(appPage ? 10 : 1));
        }
        if (id == 42) {
            const wchar_t *urls[] = {L"https://api.openai.com/v1", L"https://api.deepseek.com/v1",
                                     L"https://api.siliconflow.cn/v1", L"http://127.0.0.1:11434/v1"};
            const wchar_t *names[] = {L"OpenAI", L"DeepSeek", L"硅基流动", L"本机 Ollama"};
            HMENU list = CreatePopupMenu();
            for (int i = 0; i < int(size(urls)); ++i) AppendMenuW(list, MF_STRING, i+1, names[i]);
            RECT r{};
            GetWindowRect(field(42), &r);
            int choice = TrackPopupMenu(list, TPM_RETURNCMD | TPM_RIGHTALIGN, r.right, r.bottom, 0, h, nullptr);
            DestroyMenu(list);
            if (choice && baseURL(get(1)) != urls[choice-1]) {
                for (int i : {2,3,4}) setField(i, L"");
                setField(1, urls[choice-1]);
                for (int i : {5,6}) SendMessageW(field(i), CB_SETCURSEL, 0, 0);
                SetFocus(field(2));
            }
        }
        if (id == 12)
            refreshApps();
        if (id == 41 || id == 30) {
            auto url = baseURL(get(1));
            auto error = validateEndpoint(url, get(2));
            if (error.empty() && !cfg.key.empty() && get(2) == cfg.key && url != baseURL(cfg.url)) {
                if (MessageBoxW(h, (L"接口地址已更改。确认将原密钥用于以下地址？\n" + url).c_str(),
                                L"确认接口", MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) != IDYES) return 0;
            }
            if (!error.empty()) {
                showPage(false);
                setField(40, error);
                SetFocus(field(1));
                return 0;
            }
        }
        if (id == 41) {
            if (!IsWindowEnabled(field(41))) return 0;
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
            draft.effort = max(0, int(SendMessageW(field(5), CB_GETCURSEL, 0, 0)));
            draft.deepEffort = max(0, int(SendMessageW(field(6), CB_GETCURSEL, 0, 0)));
            if (draft.model.empty() || draft.url.empty()) {
                showPage(false);
                setField(40, L"请填写文字模型 ID");
                SetFocus(field(3));
                return 0;
            }
            try {
                auto updated = draft;
                if (appsLoaded) {
                    erase_if(updated.apps, [](const auto &item) {
                        const auto &r = item.second;
                        return r.enabled && !r.context && r.copy;
                    });
                }
                save(updated);
                cfg = std::move(updated);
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
