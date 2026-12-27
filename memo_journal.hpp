#pragma once
#include "markdown.hpp"
#include "memo_store.hpp"
namespace memo {
W journalDay, response;
bool historyOpen = false;
ULONGLONG responseUntil = 0;
enum class Reply { Action, Cleared, Greeting, Carry };
Reply replyKind = Reply::Action;
bool showing(Reply kind) {
    return replyKind == kind && GetTickCount64() < responseUntil;
}
void respond(const W &line, Reply kind = Reply::Action) {
    response = line;
    replyKind = kind;
    responseUntil = GetTickCount64() + 12000;
}
W voice(time_t now) {
    return GetTickCount64() < responseUntil ? response : rei::greeting(localTime(now));
}
W adjacentDay(const Book &b, const W &day, int direction, const W &today) {
    W nearest;
    auto consider = [&](W key) {
        if (direction < 0 ? key < day && (nearest.empty() || key > nearest)
                          : key > day && (nearest.empty() || key < nearest))
            nearest = key;
    };
    consider(today);
    for (auto &entry : b.journal)
        consider(entry.when.substr(0, 10));
    return nearest;
}
// Keep pasted links, HTML and code fences literal in journals and reviews.
W literalBlock(const W &text) {
    W body = L"    ";
    for (auto c : notes::normalize(text)) {
        body += c;
        if (c == L'\n')
            body += L"    ";
    }
    return body + L"\n\n";
}
W journalMarkdown(const Book &b, const W &day) {
    W body;
    int count = 0, finished = 0, notesCount = 0;
    for (auto &entry : b.journal) {
        if (!entry.when.starts_with(day))
            continue;
        ++count;
        finished += entry.action == L"完成";
        notesCount += entry.action == L"速记";
        body +=
            L"### " + (day.size() == 7 ? entry.when : entry.when.substr(12)) + L"　" + entry.action + L"\n\n";
        body += literalBlock(entry.text);
        if (!entry.reply.empty())
            body += L"> **绫波丽**　" + entry.reply + L"\n\n";
    }
    W label = day.size() == 7 ? L"月度档案" : L"每日记录";
    return L"# 零语  /  " + day + L"\n\n**REI　00**　 ·　" + label + L"　 /　" + to_wstring(count) +
           L" 条记录　 ·　" + to_wstring(notesCount) + L" 条速记　 ·　" + to_wstring(finished) +
           L" 次完成\n\n---\n\n" + body + L"---\n\n*本地时间　 /　记录结束*\n";
}
void exportJournal(HWND owner, const Book &b, const W &day, const W &review = {}) {
    // Take the snapshot before entering the nested file dialog message loop.
    W md =
        review.empty() ? journalMarkdown(b, day) : L"# 睡前回顾  /  " + day + L"\n\n" + literalBlock(review);
    wchar_t file[32768]{};
    wcscpy_s(file, ((review.empty() ? L"零语-" : L"零语-睡前回顾-") + day + L".md").c_str());
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof dialog;
    dialog.hwndOwner = owner;
    dialog.lpstrTitle = review.empty() ? L"导出这一天的记录" : L"导出睡前回顾";
    dialog.lpstrFilter = L"Markdown 文档 (*.md)\0*.md\0\0";
    dialog.lpstrDefExt = L"md";
    dialog.lpstrFile = file;
    dialog.nMaxFile = size(file);
    dialog.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_DONTADDTORECENT;
    if (!GetSaveFileNameW(&dialog)) {
        if (CommDlgExtendedError())
            MessageBoxW(owner, L"无法打开保存窗口。", L"零语", MB_ICONERROR);
        return;
    }
    DWORD error{};
    if (!notes::writeNote(file, md, &error))
        MessageBoxW(owner, notes::failureMessage(error).c_str(), L"零语", MB_ICONERROR);
    else
        MessageBoxW(owner, L"这一天的记录已保存。", L"零语", MB_OK);
}
} // namespace memo
