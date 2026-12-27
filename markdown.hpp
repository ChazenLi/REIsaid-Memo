#pragma once
#include <array>
#include <string_view>
#include <shobjidl.h>
namespace notes {
constexpr const wchar_t *labels[] = {L"译文", L"解读", L"举例"};
struct Note {
    W original;
    std::array<W, 3> replies;
    int current = 0;
    bool multiple() const {
        return count_if(replies.begin(), replies.end(), [](const W &s) { return !s.empty(); }) > 1;
    }
};
struct Options {
    bool combine = false, includeOriginal = false;
};
W normalize(std::wstring_view text) {
    W result;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == L'\r') {
            if (i + 1 < text.size() && text[i + 1] == L'\n')
                ++i;
            result += L'\n';
        } else
            result += text[i];
    }
    return result;
}
// Convert only paired math delimiters. Preserve TeX bodies, existing dollar
// notation and literal examples in Markdown code spans and fences.
W markdownBody(const W &reply) {
    W clean = normalize(reply), out;
    std::wstring_view s = clean;
    size_t i = 0;
    while (i < s.size()) {
        auto tail = s.substr(i);
        if (s[i] == L'`' || tail.starts_with(L"~~~")) {
            size_t n = 1;
            while (n < tail.size() && tail[n] == s[i])
                ++n;
            auto end = s.find(tail.substr(0, n), i + n);
            if (end == W::npos) {
                out += tail;
                break;
            }
            out += s.substr(i, end + n - i);
            i = end + n;
            continue;
        }
        if (tail.starts_with(L"\\\\")) {
            out += L"\\\\";
            i += 2;
            continue;
        }
        const bool block = tail.starts_with(L"\\[");
        if (block || tail.starts_with(L"\\(")) {
            auto end = s.find(block ? L"\\]" : L"\\)", i + 2);
            if (end == W::npos) {
                out += tail;
                break;
            }
            auto tex = trim(W(s.substr(i + 2, end - i - 2)));
            if (tex.empty()) {
                out += s.substr(i, end + 2 - i);
            } else if (block) {
                while (!out.empty() && iswspace(out.back()))
                    out.pop_back();
                if (!out.empty())
                    out += L"\n\n";
                out += L"$$\n" + tex + L"\n$$\n\n";
                end += 2;
                while (end < s.size() && iswspace(s[end]))
                    ++end;
                i = end;
                continue;
            } else
                out += L"$" + tex + L"$";
            i = end + 2;
            continue;
        }
        out += s[i++];
    }
    return trim(std::move(out));
}
W render(const Note &note, Options options) {
    W md = L"# 零语 阅读笔记\n\n";
    if (options.includeOriginal && !note.original.empty()) {
        // Fence arbitrary source verbatim even when it contains a code fence.
        size_t fence = 3, run = 0;
        for (auto c : note.original) {
            run = c == L'`' ? run + 1 : 0;
            fence = max(fence, run + 1);
        }
        W ticks(fence, L'`');
        md += L"## 原文\n\n" + ticks + L"text\n" + normalize(note.original) + L"\n" + ticks + L"\n\n";
    }
    for (int i = 0; i < 3; ++i) {
        if (note.replies[i].empty() || (!options.combine && i != note.current))
            continue;
        md += W(L"## ") + labels[i] + L"\n\n" + markdownBody(note.replies[i]) + L"\n\n";
    }
    md.pop_back();
    return md;
}
W suggestedName() {
    SYSTEMTIME t{};
    GetLocalTime(&t);
    wchar_t name[80]{};
    swprintf_s(name, L"零语-%04u%02u%02u-%02u%02u%02u.md", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute,
               t.wSecond);
    return name;
}
bool validTarget(const fs::path &path) {
    return lower(path.extension().wstring()) == L".md" && path.filename().wstring().find(L':') == W::npos;
}
// A write failure must leave an existing note intact. Publish the complete
// UTF-8 file by renaming a newly created sibling in the same directory.
fs::path markdownPath(fs::path file) {
    file.make_preferred();
    if (lower(file.extension().wstring()) != L".md")
        file += L".md";
    return file;
}
W failureMessage(DWORD code) {
    wchar_t buffer[512]{};
    auto count = FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, code, 0,
                                buffer, 512, nullptr);
    return L"无法写入笔记。" + (count ? trim(buffer) : L"系统错误 " + to_wstring(code)) +
           L"\n请选择其他文件名或文件夹重试。";
}
bool writeNote(const fs::path &path, const W &md, DWORD *error = nullptr, bool overwrite = true) {
    auto fail = [&](DWORD code) {
        if (error)
            *error = code;
        return false;
    };
    if (!validTarget(path))
        return fail(ERROR_INVALID_NAME);
    auto bytes = utf(md);
    if (bytes.empty() || bytes.size() > MAXDWORD)
        return fail(ERROR_INVALID_DATA);
    GUID id{};
    wchar_t guid[48]{};
    if (FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id, guid, 48))
        return fail(ERROR_GEN_FAILURE);
    fs::path tmp = path.parent_path() / (W(L".REIsaid-") + guid + L".tmp");
    auto f = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return fail(GetLastError());
    DWORD written = 0, status = ERROR_SUCCESS;
    if (!WriteFile(f, bytes.data(), DWORD(bytes.size()), &written, nullptr))
        status = GetLastError();
    else if (written != bytes.size())
        status = ERROR_WRITE_FAULT;
    else if (!FlushFileBuffers(f))
        status = GetLastError();
    if (!CloseHandle(f) && !status)
        status = GetLastError();
    if (!status) {
        if (MoveFileExW(tmp.c_str(), path.c_str(),
                        MOVEFILE_WRITE_THROUGH | (overwrite ? MOVEFILE_REPLACE_EXISTING : 0)))
            return true;
        status = GetLastError();
    }
    DeleteFileW(tmp.c_str());
    return fail(status);
}
constexpr DWORD mergeId = 201, sourceId = 202;
HRESULT prepare(IFileSaveDialog *dialog, const Note &note, IFileDialogCustomize **controls) {
    FILEOPENDIALOGOPTIONS flags{};
    const COMDLG_FILTERSPEC filter{L"Markdown 文档 (*.md)", L"*.md"};
    W title = W(L"导出") + labels[note.current] + L" · 零语";
    auto name = suggestedName();
    if (FAILED(dialog->GetOptions(&flags)) ||
        FAILED(dialog->SetOptions(flags | FOS_OVERWRITEPROMPT | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST |
                                  FOS_STRICTFILETYPES | FOS_NOCHANGEDIR | FOS_DONTADDTORECENT)) ||
        FAILED(dialog->SetFileTypes(1, &filter)) || FAILED(dialog->SetDefaultExtension(L"md")) ||
        FAILED(dialog->SetTitle(title.c_str())) || FAILED(dialog->SetFileName(name.c_str())) ||
        FAILED(dialog->QueryInterface(IID_PPV_ARGS(controls))))
        return E_FAIL;
    if (note.multiple()) {
        W label = L"合并已生成的回复（";
        for (int i = 0; i < 3; ++i)
            if (!note.replies[i].empty()) {
                label += labels[i];
                label += L"、";
            }
        label.back() = L'）';
        if (FAILED((*controls)->AddCheckButton(mergeId, label.c_str(), FALSE)))
            return E_FAIL;
    }
    if (!note.original.empty() && FAILED((*controls)->AddCheckButton(sourceId, L"附上选中的原文", FALSE)))
        return E_FAIL;
    return S_OK;
}
Options chosen(IFileDialogCustomize *controls, const Note &note) {
    BOOL merge = FALSE, original = FALSE;
    if (note.multiple())
        controls->GetCheckButtonState(mergeId, &merge);
    if (!note.original.empty())
        controls->GetCheckButtonState(sourceId, &original);
    return {merge != FALSE, original != FALSE};
}
enum class Result { Saved, Cancelled, Error };
Result saveAs(HWND owner, const Note &note, W &error) {
    error = L"无法打开 Windows 保存窗口，请稍后重试。";
    ComPtr<IFileSaveDialog> dialog;
    ComPtr<IFileDialogCustomize> controls;
    if (FAILED(
            CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog))) ||
        FAILED(prepare(dialog.Get(), note, &controls)))
        return Result::Error;
    auto hr = dialog->Show(owner);
    if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED))
        return Result::Cancelled;
    error = L"无法读取所选保存位置。请选择本地文件夹重试。";
    ComPtr<IShellItem> item;
    PWSTR path = nullptr;
    if (FAILED(hr) || FAILED(dialog->GetResult(&item)) ||
        FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)))
        return Result::Error;
    fs::path selected(path);
    CoTaskMemFree(path);
    selected.make_preferred();
    auto file = markdownPath(selected);
    bool replace = GetFileAttributesW(file.c_str()) != INVALID_FILE_ATTRIBUTES;
    // The native overwrite prompt covers only the exact name it returned.
    if (file != selected && replace) {
        W question = L"文件已存在，是否替换？\n" + file.wstring();
        if (MessageBoxW(owner, question.c_str(), L"零语", MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) != IDYES)
            return Result::Cancelled;
    }
    DWORD status = 0;
    if (writeNote(file, render(note, chosen(controls.Get(), note)), &status, replace))
        return Result::Saved;
    error = failureMessage(status);
    return Result::Error;
}
} // namespace notes
