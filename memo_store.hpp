#pragma once
#include "core.hpp"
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
};
struct Draft {
    W text;
    bool task;
    int index;
    time_t due;
};
struct Book {
    W note;
    vector<Task> tasks;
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
Book readBook(optional<Draft> *recovery = nullptr) {
    if (recovery)
        recovery->reset();
    auto path = home / L"memo.json";
    Book b;
    if (!fs::exists(path))
        return b;
    ifstream f(path, ios::binary);
    auto j = J::parse(f);
    if (j.at("version") != 1 || !j.at("tasks").is_array())
        throw runtime_error("memo format");
    b.note = wide(j.at("note"));
    b.top = j.at("top");
    b.x = j.at("x");
    b.y = j.at("y");
    for (auto &r : j.at("tasks")) {
        Task task{wide(r.at("title")), r.at("due").get<time_t>(), r.at("done").get<bool>(),
                  r.at("acknowledged").get<bool>()};
        if (task.title.empty() || task.due < 0 || (task.due && !localTime(task.due).wYear))
            throw runtime_error("memo task");
        b.tasks.push_back(std::move(task));
    }
    if (recovery && j.contains("draft")) {
        const auto &d = j.at("draft");
        Draft draft{wide(d.at("text")), d.at("task").get<bool>(), d.at("index").get<int>(),
                    d.at("due").get<time_t>()};
        if (draft.index < -1 || draft.index >= int(b.tasks.size()) || (draft.index >= 0 && !draft.task) ||
            draft.due < 0 || (draft.due && !localTime(draft.due).wYear))
            throw runtime_error("memo draft");
        *recovery = std::move(draft);
    }
    return b;
}
bool writeBook(const Book &b, const Draft *draft = nullptr) {
    try {
        J j = {{"version", 1}, {"note", utf(b.note)}, {"top", b.top}, {"x", b.x},
               {"y", b.y},     {"tasks", J::array()}};
        for (auto &t : b.tasks)
            j["tasks"].push_back({{"title", utf(t.title)},
                                  {"due", t.due},
                                  {"done", t.done},
                                  {"acknowledged", t.acknowledged}});
        if (draft)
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
