#pragma once
#include "core.hpp"
#include "rei_voice.hpp"
#include <ctime>
#include <optional>

namespace memo {
struct Task {
    W title;
    time_t due = 0;
    bool done = false, acknowledged = false;
    // Stable across Book copies while a modal dialog runs a nested message loop.
    inline static uint64_t serial = 0;
    uint64_t id = ++serial;
    bool announced = false;
    W createdDay{}; // Unknown on older tasks; don't infer it from potentially duplicate titles.
};
struct Draft {
    W text;
    bool task;
    int index;
    time_t due;
};
struct Entry {
    W when, action, text, reply;
};
struct Book {
    W note;
    vector<Task> tasks;
    optional<Draft> recovery;
    vector<Entry> journal;
    W morningDay;
    time_t lastActive = 0;
    bool top = false;
    int x = CW_USEDEFAULT, y = CW_USEDEFAULT;

    int nextDue(time_t now) const {
        int first = -1;
        for (int i = 0; i < int(tasks.size()); ++i) {
            const auto &t = tasks[i];
            if (!t.done && !t.acknowledged && t.due && t.due <= now &&
                (first < 0 || t.due < tasks[first].due))
                first = i;
        }
        return first;
    }
    void append(const W &text) {
        if (!note.empty() && note.back() != L'\n')
            note += L"\r\n";
        note += text;
    }
};

SYSTEMTIME localTime(time_t value) {
    tm t{};
    if (localtime_s(&t, &value))
        return {};
    return {WORD(t.tm_year + 1900), WORD(t.tm_mon + 1), WORD(t.tm_wday), WORD(t.tm_mday),
            WORD(t.tm_hour),        WORD(t.tm_min),     WORD(t.tm_sec),  0};
}
time_t minute(SYSTEMTIME d) {
    tm t{};
    t.tm_year = d.wYear - 1900;
    t.tm_mon = d.wMonth - 1;
    t.tm_mday = d.wDay;
    t.tm_hour = d.wHour;
    t.tm_min = d.wMinute;
    t.tm_isdst = -1;
    auto value = mktime(&t);
    // Reject normalized dates, including a skipped hour at a DST change.
    if (value < 0 || t.tm_year + 1900 != d.wYear || t.tm_mon + 1 != d.wMonth || t.tm_mday != d.wDay ||
        t.tm_hour != d.wHour || t.tm_min != d.wMinute)
        return -1;
    return value;
}
W stamp(time_t value) {
    auto d = localTime(value);
    wchar_t buf[32]{};
    swprintf_s(buf, L"%04d-%02d-%02d  %02d:%02d", d.wYear, d.wMonth, d.wDay, d.wHour, d.wMinute);
    return buf;
}
W dayOf(time_t t) {
    return stamp(t).substr(0, 10);
}
void record(Book &b, const W &action, const W &text, const string &scene = {}, time_t at = time(nullptr)) {
    W when = stamp(at);
    if (action != L"提醒")
        b.lastActive = at;
    // Repeated typing updates the day's one manual snapshot, never a log of keystrokes.
    if (action == L"便签快照") {
        auto day = when.substr(0, 10);
        auto old = find_if(b.journal.rbegin(), b.journal.rend(),
                           [&](auto &e) { return e.action == action && e.when.starts_with(day); });
        if (old != b.journal.rend())
            b.journal.erase(next(old).base());
    }
    b.journal.push_back({when, action, text, scene.empty() ? W{} : rei::say(scene, b.journal.size())});
}
W taskText(const Task &t) {
    return t.title + (t.due ? L"\r\n提醒时间  " + stamp(t.due) : W{});
}
Book readBook() {
    auto path = home / L"memo.json";
    Book b;
    if (!fs::exists(path))
        return b;
    ifstream f(path, ios::binary);
    auto j = J::parse(f);
    if ((j.at("version") != 1 && j.at("version") != 2) || !j.at("tasks").is_array())
        throw runtime_error("memo format");
    b.note = wide(j.at("note"));
    b.morningDay = wide(j.value("morningDay", string{}));
    b.lastActive = j.value("lastActive", time_t{});
    if (b.lastActive < 0 || (b.lastActive && !localTime(b.lastActive).wYear))
        throw runtime_error("memo activity");
    b.top = j.at("top");
    b.x = j.at("x");
    b.y = j.at("y");
    for (auto &r : j.at("tasks")) {
        Task task{wide(r.at("title")), r.at("due").get<time_t>(), r.at("done").get<bool>(),
                  r.at("acknowledged").get<bool>()};
        if (task.title.empty() || task.due < 0 || (task.due && !localTime(task.due).wYear))
            throw runtime_error("memo task");
        task.announced = r.value("announced", false);
        task.createdDay = wide(r.value("createdDay", string{}));
        b.tasks.push_back(std::move(task));
    }
    if (j.at("version") == 2) {
        if (!j.at("journal").is_array())
            throw runtime_error("memo journal");
        for (const auto &row : j.at("journal")) {
            Entry e{wide(row.at("when")), wide(row.at("action")), wide(row.at("text")),
                    wide(row.at("reply"))};
            if (e.when.size() != 17 || e.when.find_first_not_of(L"0123456789- :") != W::npos ||
                e.action.empty())
                throw runtime_error("memo entry");
            b.journal.push_back(std::move(e));
        }
    }
    if (j.contains("draft")) {
        const auto &d = j.at("draft");
        Draft draft{wide(d.at("text")), d.at("task").get<bool>(), d.at("index").get<int>(),
                    d.at("due").get<time_t>()};
        if (draft.index < -1 || draft.index >= int(b.tasks.size()) || (draft.index >= 0 && !draft.task) ||
            draft.due < 0 || (draft.due && !localTime(draft.due).wYear))
            throw runtime_error("memo draft");
        b.recovery = std::move(draft);
    }
    return b;
}
bool writeBook(const Book &b) {
    try {
        J j = {{"version", 2},
               {"note", utf(b.note)},
               {"top", b.top},
               {"x", b.x},
               {"morningDay", utf(b.morningDay)},
               {"lastActive", b.lastActive},
               {"y", b.y},
               {"tasks", J::array()},
               {"journal", J::array()}};
        for (const auto &e : b.journal)
            j["journal"].push_back({{"when", utf(e.when)},
                                    {"action", utf(e.action)},
                                    {"text", utf(e.text)},
                                    {"reply", utf(e.reply)}});
        for (auto &t : b.tasks)
            j["tasks"].push_back({{"title", utf(t.title)},
                                  {"due", t.due},
                                  {"done", t.done},
                                  {"createdDay", utf(t.createdDay)},
                                  {"announced", t.announced},
                                  {"acknowledged", t.acknowledged}});
        if (auto &draft = b.recovery)
            j["draft"] = {{"text", utf(draft->text)},
                          {"task", draft->task},
                          {"index", draft->index},
                          {"due", draft->due}};
        fs::create_directories(home);
        auto tmp = home / L"memo.tmp";
        ofstream f(tmp, ios::binary);
        f << j.dump(2);
        f.close();
        return f && MoveFileExW(tmp.c_str(), (home / L"memo.json").c_str(),
                                MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    } catch (...) {
        return false;
    }
}
} // namespace memo
