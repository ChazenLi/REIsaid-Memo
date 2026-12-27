#pragma once
#include <sstream>
namespace rei {
using Lines = map<string, vector<W>>;
Lines parse(const string &text) {
    Lines lines;
    istringstream in(text);
    for (string row; getline(in, row);) {
        if (row.starts_with("\xef\xbb\xbf"))
            row.erase(0, 3);
        auto eq = row.find('=');
        if (eq == string::npos || !eq || row.front() == '#')
            continue;
        auto line = trim(wide(row.substr(eq + 1)));
        if (!line.empty() && line.size() <= 17 && line.find_first_of(L"\t\r\n\ufffd") == W::npos &&
            line.find(L'\0') == W::npos)
            lines[row.substr(0, eq)].push_back(std::move(line));
    }
    return lines;
}
Lines load() {
    Lines result;
    auto module = GetModuleHandleW(nullptr);
    auto res = FindResourceW(module, MAKEINTRESOURCEW(401), RT_RCDATA);
    if (res) {
        auto bytes = static_cast<const char *>(LockResource(LoadResource(module, res)));
        if (bytes)
            result = parse(string(bytes, SizeofResource(module, res)));
    }
    // The bundled text works even when the user moves just the executable.
    wchar_t exe[32768]{};
    if (GetModuleFileNameW(nullptr, exe, size(exe))) {
        ifstream file(fs::path(exe).parent_path() / L"REI-lines.txt", ios::binary | ios::ate);
        if (file && file.tellg() > 0 && file.tellg() <= 65536) {
            string bytes(size_t(file.tellg()), '\0');
            file.seekg(0);
            if (file.read(bytes.data(), bytes.size()))
                for (auto &[key, lines] : parse(bytes))
                    if (result.contains(key))
                        result[key] = std::move(lines);
        }
    }
    return result;
}
W say(const string &scene, size_t n = 0) {
    static const Lines lines = load();
    auto it = lines.find(scene);
    if (it == lines.end())
        return L"嗯。我在。";
    return it->second[n % it->second.size()];
}
W greeting(SYSTEMTIME t) {
    return say(t.wHour < 5 || t.wHour >= 22 ? "night"
               : t.wHour < 11               ? "morning"
               : t.wHour < 17               ? "day"
                                            : "evening",
               t.wDay);
}
} // namespace rei
