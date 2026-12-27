#pragma once
#include "capture.hpp"
#include <shobjidl.h>
#include <algorithm>
struct KnownApp {
    const wchar_t *file;
    const wchar_t *title;
    const wchar_t *relative;
};
constexpr KnownApp known[] = {
    {L"msedge.exe", L"Microsoft Edge", L"Microsoft\\Edge\\Application"},
    {L"chrome.exe", L"Google Chrome", L"Google\\Chrome\\Application"},
    {L"firefox.exe", L"Mozilla Firefox", L"Mozilla Firefox"},
    {L"pdfcraft.exe", L"PdfCraft", L"Craft\\pdf"},
    {L"craft.exe", L"Craft", L"Programs\\Craft"},
    {L"winword.exe", L"Microsoft Word", L"Microsoft Office\\root\\Office16"},
    {L"acrobat.exe", L"Adobe Acrobat", L"Adobe\\Acrobat DC\\Acrobat"},
    {L"acrord32.exe", L"Adobe Acrobat Reader", L"Adobe\\Acrobat Reader DC\\Reader"},
    {L"foxitpdfreader.exe", L"Foxit PDF Reader", L"Foxit Software\\Foxit PDF Reader"},
    {L"sumatrapdf.exe", L"SumatraPDF", L"SumatraPDF"},
    {L"wps.exe", L"WPS 文字", L"Kingsoft\\WPS Office"},
    {L"wpspdf.exe", L"WPS PDF", L"Kingsoft\\WPS Office"},
    {L"zotero.exe", L"Zotero", L"Zotero"},
    {L"lightcraft.exe", L"LightCraft", L"Craft\\light"},
    {L"vectorcraft.exe", L"VectorCraft", L"Craft\\vector"}};
int rankApp(const W &p) {
    auto file = lower(fs::path(p).filename().wstring());
    for (size_t i = 0; i < std::size(known); ++i)
        if (file == known[i].file)
            return int(i);
    return 100;
}
W appName(const W &p) {
    int i = rankApp(p);
    return i == 100 ? fs::path(p).filename().wstring() : W(known[i].title);
}
void detected(Config &dest, W path) {
    path = trim(path);
    if (path.size() > 1 && path.front() == L'"' && path.back() == L'"')
        path = path.substr(1, path.size() - 2);
    if (path.size() < 4 || path[1] != L':' || rankApp(path) == 100)
        return;
    auto attrs = GetFileAttributesW(path.c_str());
    if (attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_DIRECTORY))
        dest.apps.try_emplace(lower(path));
}
void discover(Config &dest) {
    for (auto &app : known) {
        W sub = W(L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\") + app.file;
        for (auto root : {HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE}) {
            for (auto arch : {RRF_SUBKEY_WOW6464KEY, RRF_SUBKEY_WOW6432KEY}) {
                wchar_t value[4096]{};
                DWORD len = sizeof value;
                if (RegGetValueW(root, sub.c_str(), nullptr, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | arch,
                                 nullptr, value, &len) == ERROR_SUCCESS)
                    detected(dest, value);
            }
        }
        for (auto var : {L"ProgramFiles", L"ProgramFiles(x86)", L"LOCALAPPDATA"}) {
            wchar_t dir[2048]{};
            DWORD n = GetEnvironmentVariableW(var, dir, 2048);
            if (n && n < 2048)
                detected(dest, (fs::path(dir) / app.relative / app.file).wstring());
        }
    }
    // Read local start-menu shortcuts without resolving missing targets or launching files.
    for (int folder :
         {CSIDL_PROGRAMS, CSIDL_COMMON_PROGRAMS, CSIDL_DESKTOPDIRECTORY, CSIDL_COMMON_DESKTOPDIRECTORY}) {
        wchar_t dir[MAX_PATH]{};
        if (FAILED(SHGetFolderPathW(nullptr, folder, nullptr, 0, dir)) || dir[1] != L':')
            continue;
        error_code ec;
        fs::recursive_directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec), end;
        for (int count = 0; !ec && it != end && count < 3000; it.increment(ec), ++count) {
            if (it.depth() >= 4 || folder == CSIDL_DESKTOPDIRECTORY ||
                folder == CSIDL_COMMON_DESKTOPDIRECTORY)
                it.disable_recursion_pending();
            auto &path = it->path();
            if (lower(path.extension().wstring()) != L".lnk")
                continue;
            W s = lower(path.stem().wstring());
            bool match = false;
            for (auto token : {L"craft", L"chrome", L"firefox", L"edge", L"acrobat", L"pdf", L"foxit",
                               L"word", L"wps", L"zotero", L"福昕"})
                if (s.find(token) != W::npos) {
                    match = true;
                    break;
                }
            if (!match)
                continue;
            ComPtr<IShellLinkW> link;
            ComPtr<IPersistFile> file;
            if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                                        IID_PPV_ARGS(&link))) ||
                FAILED(link.As(&file)) || FAILED(file->Load(path.c_str(), STGM_READ)))
                continue;
            wchar_t target[4096]{};
            if (link->GetPath(target, 4096, nullptr, SLGP_RAWPATH) == S_OK)
                detected(dest, target);
        }
    }
}
