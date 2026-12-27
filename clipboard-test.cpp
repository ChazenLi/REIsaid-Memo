// A private in-memory clipboard for testing ClipBackup with real Win32 HGLOBALs.
// All clipboard data and ownership operations below are redirected before including capture.hpp.
#include "core.hpp"
#include <mutex>
#include <iostream>
namespace fake {
map<UINT, HGLOBAL> data;
int count() { return int(data.size()); }
bool available(UINT f) { return data.contains(f); }
UINT next(UINT f) {
    auto it = data.upper_bound(f);
    SetLastError(0);
    return it == data.end() ? 0 : it->first;
}
HGLOBAL get(UINT f) { return available(f) ? data.at(f) : nullptr; }
HGLOBAL set(UINT f, HGLOBAL h) {
    if (!h || available(f))
        return nullptr;
    data.emplace(f, h);
    return h;
}
bool clear() {
    for (auto &entry : data)
        GlobalFree(entry.second);
    data.clear();
    return true;
}
} // namespace fake
#define CountClipboardFormats fake::count
#define IsClipboardFormatAvailable fake::available
#define EnumClipboardFormats fake::next
#define GetClipboardData fake::get
#define SetClipboardData fake::set
#define EmptyClipboard fake::clear
#include "capture.hpp"
int main() {
    std::map<UINT, vector<BYTE>> payload;
    auto put = [&](UINT f, const void *p, size_t n) {
        auto data = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, n);
        if (!data)
            return false;
        auto ptr = GlobalLock(data);
        if (!ptr)
            return false;
        memcpy(ptr, p, n);
        GlobalUnlock(data);
        payload[f] = vector<BYTE>((BYTE *)p, (BYTE *)p + n);
        return SetClipboardData(f, data) != nullptr;
    };
    if (!EmptyClipboard())
        return 14;
    struct {
        DROPFILES df;
        wchar_t paths[70];
    } files{};
    files.df.pFiles = sizeof(DROPFILES);
    files.df.fWide = TRUE;
    wcscpy_s(files.paths, L"C:\\fixture\\test.png");
    if (!put(CF_HDROP, &files, sizeof files))
        return 15;
    for (auto label : {L"UniformResourceLocatorW", L"UniformResourceLocator", L"WeChat_RichEdit_Format",
                       L"QQ_Unicode_RichEdit_Format", L"x-application-mimetype-xwechat", L"image/png",
                       L"image/bmp", L"image/jpeg", L"image/jpg", L"image/pbm", L"image/pgm", L"image/ppm",
                       L"image/webp", L"image/xbm", L"image/xpm"}) {
        if (!put(RegisterClipboardFormatW(label), label, 2 * (wcslen(label) + 1)))
            return 16;
    }
    struct {
        BITMAPINFOHEADER header;
        DWORD pixel;
    } bitmap{};
    bitmap.header.biSize = sizeof(BITMAPINFOHEADER);
    bitmap.header.biBitCount = 32;
    bitmap.header.biPlanes = 1;
    bitmap.header.biWidth = bitmap.header.biHeight = 1;
    bitmap.pixel = 0xff115577;
    if (!put(CF_DIB, &bitmap, sizeof bitmap))
        return 17;
ClipBackup backup;
    if (!backup.save())
        return 19;
    if (!EmptyClipboard() || !SetClipboardData(CF_UNICODETEXT, block(L"sample expression")) ||
        readClip() != L"sample expression" || !backup.restore())
        return 20;
    for (auto &[f, bytes] : payload) {
        auto data = GetClipboardData(f);
        if (!data || GlobalSize(data) < bytes.size())
            return 22;
        auto ptr = GlobalLock(data);
        if (!ptr || memcmp(ptr, bytes.data(), bytes.size()))
            return 23;
        GlobalUnlock(data);
    }
    if (IsClipboardFormatAvailable(CF_UNICODETEXT))
        return 24;
    std::cout << "PASS file, image and metadata restored: " << payload.size() << " blocks\n";
    if (!EmptyClipboard() || !SetClipboardData(CF_HDROP, block(L"test")) ||
        !SetClipboardData(RegisterClipboardFormatW(L"PrivateTestHandle"), block(L"opaque")))
        return 25;
    ClipBackup refused;
    if (refused.save() || !IsClipboardFormatAvailable(CF_HDROP))
        return 26;
    std::cout << "PASS private format blocks replacement\n";
    fake::clear();
    return 0;
}
