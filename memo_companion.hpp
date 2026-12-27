#pragma once
#include "memo_store.hpp"
#include <chrono>
#include <set>

namespace memo {
// Calendar arithmetic, not elapsed hours: a local day can be 23 or 25 hours long.
W calendarKey(std::chrono::sys_days day) {
    auto d = std::chrono::year_month_day(day);
    wchar_t s[16]{};
    swprintf_s(s, L"%04d-%02u-%02u", int(d.year()), unsigned(d.month()), unsigned(d.day()));
    return s;
}
struct Brief {
    W day;
    vector<int> today, yesterday;
    int streak = 0;
    bool activeToday = false;
};
Brief summarize(const Book &b, time_t now) {
    using namespace std::chrono;
    auto t = localTime(now);
    sys_days date = year(t.wYear) / month(t.wMonth) / day(t.wDay);
    Brief result;
    result.day = calendarKey(date);
    auto previous = calendarKey(date - days{1});
    for (int i = 0; i < int(b.tasks.size()); ++i) {
        const auto &task = b.tasks[i];
        if (task.done)
            continue;
        auto key = task.due ? dayOf(task.due) : task.createdDay;
        if (task.due && key == result.day)
            result.today.push_back(i);
        if (key == previous)
            result.yesterday.push_back(i);
    }
    for (auto rows : {&result.today, &result.yesterday})
        stable_sort(rows->begin(), rows->end(), [&](int a, int c) {
            auto x = b.tasks[a].due, y = b.tasks[c].due;
            return x && (!y || x < y);
        });
    set<W> active;
    for (auto &e : b.journal)
        if (!passive(e.action))
            active.insert(e.when.substr(0, 10));
    result.activeToday = active.contains(result.day);
    if (!result.activeToday)
        date -= days{1};
    while (active.contains(calendarKey(date))) {
        ++result.streak;
        date -= days{1};
    }
    return result;
}
bool quietHour(int hour) {
    return hour >= 22 || hour < 5;
}
// Called only on an intentional visit. Passive reminders never reset the absence clock.
string visit(Book &b, const Brief &brief, time_t now) {
    auto hour = localTime(now).wHour;
    bool away = b.lastActive && now - b.lastActive >= 4 * 3600;
    bool newDay = !b.lastActive || dayOf(b.lastActive) != brief.day;
    b.lastActive = now;
    if (quietHour(hour))
        return {};
    bool morning = hour < 11 && b.morningDay != brief.day;
    if (morning)
        b.morningDay = brief.day;
    if (morning || newDay) {
        if (brief.streak >= 7 && brief.streak % 7 == 0)
            return "week";
        if (!brief.yesterday.empty())
            return "carry";
        if (morning)
            return brief.today.empty() ? "openmorning" : "agenda";
    }
    return away ? "return" : "";
}
int companionPortrait(const Config &c, bool due, bool writing, bool cleared) {
    if (c.frame || !c.rotatePortrait || !c.reactPortrait)
        return c.portrait;
    if (due)
        return 4; // 迎风回首
    if (writing)
        return 3; // 晴空侧颜
    if (cleared)
        return 1; // 水彩微笑
    return c.portrait;
}
W briefTitle(const Task &task) {
    W line = task.title.substr(0, task.title.find_first_of(L"\r\n"));
    if (line.size() > 40) {
        line.resize(40);
        if (IS_HIGH_SURROGATE(line.back()))
            line.pop_back();
        line += L"…";
    }
    replace(line.begin(), line.end(), L'\t', L' ');
    return (task.due ? stamp(task.due).substr(12) : L"未定时") + L"  " + line;
}
} // namespace memo
