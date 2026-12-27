#pragma once
// Included after Memo's board and persistence helpers, before the editor message handlers.
namespace memo {
enum Tool { Focus = 300, Recap, Search, Startup, Speech, Evening, Backup, BackupNow, OpenBackups };
enum class BubbleType { Action, Recap, Rest };
HWND bubble{};
BubbleType bubbleType{};
W bubbleLine;
ULONGLONG bubbleExpiry{};
void placeBubble() {
    RECT ball{};
    BOOL visible = IsWindowVisible(bar);
    if (visible)
        GetWindowRect(bar, &ball);
    MONITORINFO info{sizeof(MONITORINFO), {}, {}, 0};
    GetMonitorInfoW(MonitorFromWindow(visible ? bar : board, MONITOR_DEFAULTTONEAREST), &info);
    auto a = info.rcWork;
    int gap = scale(bubble, 10), w = scale(bubble, 292), h = scale(bubble, 68);
    if (!visible)
        ball = {a.right - w, a.bottom, a.right - gap, a.bottom};
    LONG x = clamp(ball.right - w, a.left, max(a.left, a.right - w));
    LONG y = ball.top - gap - h;
    if (y < a.top)
        y = ball.bottom + gap;
    SetWindowPos(bubble, HWND_TOPMOST, x, clamp(y, a.top, max(a.top, a.bottom - h)), w, h, SWP_NOACTIVATE);
}
LRESULT CALLBACK bubbleProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    if (msg == WM_MOUSEACTIVATE)
        return MA_NOACTIVATE;
    if (msg == WM_ERASEBKGND)
        return 1;
    if (msg == WM_DPICHANGED) {
        placeBubble();
        return 0;
    }
    if (msg == WM_SIZE) {
        SetWindowRgn(h, CreateRoundRectRgn(0, 0, LOWORD(l) + 1, HIWORD(l) + 1, scale(h, 22), scale(h, 22)),
                     TRUE);
        return 0;
    }
    if (msg == WM_PAINT || msg == WM_PRINTCLIENT) {
        PAINTSTRUCT ps{};
        auto dc = msg == WM_PAINT ? BeginPaint(h, &ps) : HDC(w);
        RECT r{};
        GetClientRect(h, &r);
        glassDC(dc, r, GetDpiForWindow(h), [](Glass &g) {
            g.d->Clear(ColorF(skin::border));
            g.box(1, 1, 290, 66, 11, skin::white);
            skin::gradient(g, RectF(2, 11, 260, 57), Point2F(2, 0), Point2F(110, 0),
                           {{0, ColorF(0xf1f6ff)}, {1, ColorF(skin::white)}});
            auto tint = bubbleType == BubbleType::Rest ? skin::teal : skin::cobalt;
            g.box(1, 21, 4, 26, 2, tint);
            W label = bubbleType == BubbleType::Rest    ? L"专注结束   /   点击收起"
                      : bubbleType == BubbleType::Recap ? L"睡前回顾   /   点击查看"
                                                        : L"绫波丽   /   REI 00";
            g.text(label, 19, 9, 248, 12, tint, true);
            skin::icon(g, Hide, 271, 18, muted);
            g.text(bubbleLine, 19, 31, 261, 14, ink, true);
        });
        if (msg == WM_PAINT)
            EndPaint(h, &ps);
        return 0;
    }
    if (msg == WM_LBUTTONUP || msg == WM_CLOSE) {
        if (bubbleType == BubbleType::Rest) {
            Book next = book;
            next.focusReady = false;
            if (!commit(std::move(next), h))
                return 0;
            InvalidateRect(bar, nullptr, FALSE);
        }
        ShowWindow(h, SW_HIDE);
        if (msg == WM_LBUTTONUP && bubbleType == BubbleType::Recap && GET_X_LPARAM(l) < scale(h, 256))
            openReview();
        return 0;
    }
    return DefWindowProcW(h, msg, w, l);
}
bool createBubble() {
    WNDCLASSW wc{};
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"REIsaid.Memo.Bubble";
    wc.lpfnWndProc = bubbleProc;
    wc.hCursor = LoadCursorW(nullptr, IDC_HAND);
    if (!RegisterClassW(&wc))
        return false;
    bubble = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST, wc.lpszClassName,
                             L"零语 Memo · 陪伴气泡", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, wc.hInstance,
                             nullptr);
    return bubble != nullptr;
}
void showBubble(BubbleType type, W line, time_t now) {
    if (ringing >= 0 || IsWindowVisible(overlay))
        return;
    if (type != BubbleType::Rest &&
        (!book.bubbles || book.focusReady || !IsWindowVisible(bar) || quietHour(localTime(now).wHour)))
        return;
    bubbleType = type;
    bubbleLine = std::move(line);
    bubbleExpiry = GetTickCount64() + (type == BubbleType::Recap ? 20000 : 6000);
    placeBubble();
    InvalidateRect(bubble, nullptr, FALSE);
    ShowWindow(bubble, SW_SHOWNOACTIVATE);
}
void actionReply(const W &line, Reply kind = Reply::Action) {
    respond(line, kind);
    redrawFaces();
    showBubble(BubbleType::Action, line, time(nullptr));
}
bool makeBackup(bool full) {
    if (!flush() || !backupBook(book, time(nullptr), full)) {
        backupError = true;
        backupAfter = GetTickCount64() + 60000;
        return false;
    }
    backupError = backupAll = false;
    backupAfter = 0;
    return true;
}
void routineTick(time_t now) {
    if (book.autoBackup && backupAfter && !dirty && GetTickCount64() >= backupAfter) {
        makeBackup(backupAll);
        InvalidateRect(board, nullptr, FALSE);
    }
    if (finishFocus(book, now)) {
        dirty = true;
        flush();
        if (historyOpen)
            loadDay(journalDay);
    }
    if (book.focusUntil || book.focusReady)
        InvalidateRect(bar, nullptr, FALSE);
    if (ringing >= 0 || IsWindowVisible(overlay)) {
        ShowWindow(bubble, SW_HIDE);
        return;
    }
    if (book.focusReady) {
        if (!IsWindowVisible(bubble) || bubbleType != BubbleType::Rest) {
            auto latest = find_if(book.journal.rbegin(), book.journal.rend(),
                                  [](auto &e) { return e.action == L"专注结束"; });
            showBubble(BubbleType::Rest, latest == book.journal.rend() ? rei::say("rest") : latest->reply,
                       now);
        }
        return;
    }
    if (IsWindowVisible(bubble) &&
        (GetTickCount64() >= bubbleExpiry || !IsWindowVisible(bar) || !book.bubbles))
        ShowWindow(bubble, SW_HIDE);
    if (reviewDue(book, now) && !book.focusUntil && !IsWindowVisible(bubble) && IsWindowVisible(bar) &&
        (brief.activeToday || pendingCount() > 0)) {
        auto review = reviewOf(book, dayOf(now));
        book.reviewDay = dayOf(now);
        dirty = true;
        flush();
        showBubble(BubbleType::Recap, review.summary(), now);
    }
}
void focusCommand() {
    if (book.focusReady && !book.focusUntil) {
        Book next = book;
        next.focusReady = false;
        if (commit(std::move(next), mainWin)) {
            ShowWindow(bubble, SW_HIDE);
            redrawFaces();
        }
        return;
    }
    bool stop = book.focusUntil != 0;
    if (stop &&
        MessageBoxW(mainWin, L"提前结束这一轮专注？", L"零语 Memo", MB_YESNO | MB_DEFBUTTON2) != IDYES)
        return;
    if (stop && !book.focusUntil)
        return;
    auto now = time(nullptr);
    Book next = book;
    next.focusUntil = stop ? 0 : now + 25 * 60;
    record(next, stop ? L"专注中止" : L"开始专注",
           stop ? L"提前结束" : L"25 分钟 · 预计结束 " + stamp(next.focusUntil), stop ? "stop" : "focus",
           now);
    if (commit(std::move(next), mainWin)) {
        actionReply(book.journal.back().reply);
        if (historyOpen)
            loadDay(journalDay);
    }
}
void appendTools(HMENU menu) {
    W focus = focusLabel(book, time(nullptr));
    if (book.focusUntil)
        focus += L" · 提前结束";
    if (book.focusReady)
        focus += L" · 收起";
    AppendMenuW(menu, MF_STRING, Focus, focus.c_str());
    AppendMenuW(menu, MF_STRING, Recap, L"睡前回顾");
    AppendMenuW(menu, MF_STRING, Search, L"记忆档案与搜索\tCtrl+F");
    auto options = CreatePopupMenu();
    auto flag = [&](int id, bool checked, const wchar_t *label) {
        AppendMenuW(options, MF_STRING | (checked ? MF_CHECKED : 0), id, label);
    };
    flag(Startup, startupEnabled(), L"登录 Windows 时启动");
    flag(Speech, book.bubbles, L"悬浮球旁的对白气泡");
    flag(Evening, book.eveningReview, L"21:30 睡前回顾气泡");
    AppendMenuW(options, MF_SEPARATOR, 0, nullptr);
    flag(Backup, book.autoBackup, L"自动备份与月度归档");
    AppendMenuW(options, MF_STRING, BackupNow, L"立即备份");
    AppendMenuW(options, MF_STRING, OpenBackups, L"打开备份目录");
    AppendMenuW(menu, MF_POPUP, UINT_PTR(options), backupError ? L"陪伴设置 · 备份失败" : L"陪伴设置与备份");
}
void toolCommand(int choice) {
    if (choice == Focus) {
        focusCommand();
        return;
    }
    if (choice == Recap) {
        openReview();
        return;
    }
    if (choice == Search) {
        openSearch();
        return;
    }
    if (choice == Startup) {
        auto path = startupShortcut();
        bool enabled = startupEnabled();
        if (MessageBoxW(mainWin,
                        enabled ? L"从当前用户的启动文件夹移除零语 Memo 快捷方式？"
                                : L"在当前用户的启动文件夹添加快捷方式？登录后会在托盘和悬浮球运行。",
                        L"零语 Memo", MB_YESNO | MB_DEFBUTTON2) != IDYES)
            return;
        if (!(enabled ? DeleteFileW(path.c_str()) : createShortcut(path)))
            MessageBoxW(mainWin, L"无法更改登录启动设置。", L"零语 Memo", MB_ICONERROR);
        return;
    }
    if (choice == BackupNow) {
        if (!dirty && GetFileAttributesW((home / L"memo.json").c_str()) == INVALID_FILE_ATTRIBUTES)
            dirty = true;
        bool ok = makeBackup(true);
        MessageBoxW(mainWin, ok ? L"便签、时间线和月度档案已备份。" : L"备份失败，请检查磁盘空间与目录权限。",
                    L"零语 Memo", ok ? MB_OK : MB_ICONERROR);
        return;
    }
    if (choice == OpenBackups) {
        if (INT_PTR(ShellExecuteW(mainWin, L"open", backupDir().c_str(), nullptr, nullptr, SW_SHOWNORMAL)) <=
            32)
            MessageBoxW(mainWin, L"还不能打开备份目录，请先尝试立即备份。", L"零语 Memo", MB_OK);
        return;
    }
    Book next = book;
    if (choice == Speech)
        next.bubbles = !next.bubbles;
    else if (choice == Evening)
        next.eveningReview = !next.eveningReview;
    else if (choice == Backup)
        next.autoBackup = !next.autoBackup;
    else
        return;
    if (!commit(std::move(next), mainWin))
        return;
    if ((!book.bubbles && bubbleType != BubbleType::Rest) ||
        (!book.eveningReview && bubbleType == BubbleType::Recap))
        ShowWindow(bubble, SW_HIDE);
    if (choice == Backup) {
        backupAll = true;
        backupError = false;
    }
}
} // namespace memo
