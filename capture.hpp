#pragma once
#include "core.hpp"
#include <mutex>
bool current(const Job &j) {
    return (!j.epoch || j.epoch == selectionEpoch) && j.id == serial && GetForegroundWindow() == j.src &&
           process(j.src) == j.path;
}
struct Apartment {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ~Apartment() {
        if (SUCCEEDED(hr))
            CoUninitialize();
    }
};
W rangeText(IUIAutomationTextRange *r, int limit) {
    BSTR b = nullptr;
    W s;
    if (SUCCEEDED(r->GetText(limit, &b)) && b)
        s.assign(b, SysStringLen(b));
    SysFreeString(b);
    return s;
}
W sentence(W l, const W &s, W r) {
    if (s.size() > 240 || s.find_first_of(L"\r\n") != W::npos)
        return {};
    W stops = L".?!。！？\r\n";
    auto a = l.find_last_of(stops), b = r.find_first_of(stops);
    if ((a == W::npos && l.size() >= 199) || (b == W::npos && r.size() >= 199))
        return {};
    W before = l.substr(a == W::npos ? 0 : a + 1), after = r.substr(0, b == W::npos ? b : b + 1);
    if (before.find(L"  ") != W::npos || after.find(L"  ") != W::npos)
        return {};
    W v = trim(before + s + after);
    return v == s || v.size() > 480 ? L"" : v;
}
bool samePid(HWND a, HWND b) {
    DWORD x = 0, y = 0;
    GetWindowThreadProcessId(a, &x);
    GetWindowThreadProcessId(b, &y);
    return x && x == y;
}
W readClip() {
    auto h = GetClipboardData(CF_UNICODETEXT);
    if (!h || GlobalSize(h) > 1024 * 1024)
        return {};
    auto p = (wchar_t *)GlobalLock(h);
    if (!p)
        return {};
    W s(p, wcsnlen(p, GlobalSize(h) / sizeof(wchar_t)));
    GlobalUnlock(h);
    return s;
}
HGLOBAL block(const W &s) {
    auto h = GlobalAlloc(GMEM_MOVEABLE, (s.size() + 1) * 2);
    if (!h)
        return nullptr;
    void *p = GlobalLock(h);
    if (!p) {
        GlobalFree(h);
        return nullptr;
    }
    memcpy(p, s.c_str(), (s.size() + 1) * 2);
    GlobalUnlock(h);
    return h;
}
bool copyText(const W &s) {
    auto h = block(s);
    if (!h)
        return false;
    if (!OpenClipboard(mainWin)) {
        GlobalFree(h);
        return false;
    }
    bool done = EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, h);
    if (!done)
        GlobalFree(h);
    CloseClipboard();
    return done;
}
// Only clone known HGLOBAL formats. Never read unrelated clipboard content as a translation.
W clipName(UINT f) {
    wchar_t buf[180]{};
    GetClipboardFormatNameW(f, buf, 180);
    return buf;
}
bool imageFormat(UINT f) {
    if (f == CF_DIB || f == CF_DIBV5)
        return true;
    if (f < 0xc000)
        return false;
    W n = clipName(f);
    return n == L"PNG" || n == L"JFIF" || n == L"WeChatScreenshotFormat" ||
           n == L"application/x-capturer-status" || n == L"image/png" || n == L"image/bmp" ||
           n == L"image/jpeg" || n == L"image/jpg" || n == L"image/pbm" || n == L"image/pgm" ||
           n == L"image/ppm" || n == L"image/webp" || n == L"image/xbm" || n == L"image/xpm";
}
bool auxiliary(UINT f) {
    wchar_t buf[160]{};
    if (!GetClipboardFormatNameW(f, buf, 160))
        return false;
    W n = buf;
    return n == L"Chromium internal source RFH token" || n == L"Chromium internal source URL" ||
           n == L"HTML Format" || n == L"Rich Text Format" || n == L"HTML Format (WebKit)" ||
           n == L"text/html" || n == L"text/_moz_htmlcontext" || n == L"text/_moz_htmlinfo" ||
           n == L"UniformResourceLocatorW" || n == L"UniformResourceLocator" || n == L"UTF8_STRING" ||
           n == L"text/x-moz-url-priv" || n == L"text/x-moz-url" || n == L"Mozilla HTML Context" ||
           n == L"Mozilla HTML Info" || n == L"WeChat_RichEdit_Format" ||
           n == L"QQ_Unicode_RichEdit_Format" || n == L"x-application-mimetype-xwechat" ||
           n == L"Preferred DropEffect" || n == L"FileNameW" || n == L"FileName";
}
// CF_HDROP is a self-contained DROPFILES memory block. Never follow its paths.
bool primaryFormat(UINT f) { return f == CF_UNICODETEXT || f == CF_DIB || f == CF_DIBV5 || f == CF_HDROP; }
bool backupFormat(UINT f) { return primaryFormat(f) || f == CF_LOCALE || auxiliary(f) || imageFormat(f); }
struct ClipBackup {
    vector<pair<UINT, HGLOBAL>> blocks;
    ~ClipBackup() {
        for (auto &[f, h] : blocks)
            if (h)
                GlobalFree(h);
    }
    bool save() {
        if (!CountClipboardFormats())
            return true;
        const bool dib = IsClipboardFormatAvailable(CF_DIB);
        if (!dib && !IsClipboardFormatAvailable(CF_UNICODETEXT) && !IsClipboardFormatAvailable(CF_HDROP) &&
            !IsClipboardFormatAvailable(CF_DIBV5))
            return false;
        size_t total = 0;
        UINT f = 0;
        for (;;) {
            SetLastError(ERROR_SUCCESS);
            f = EnumClipboardFormats(f);
            if (!f) {
                if (GetLastError() != ERROR_SUCCESS)
                    return false;
                break;
            }
            if (f == CF_TEXT || f == CF_OEMTEXT)
                continue;
            // Windows regenerates CF_BITMAP from CF_DIB. OLE transport handles must never be replayed.
            if (dib && f == CF_BITMAP)
                continue;
            if (f >= 0xc000 && (clipName(f) == L"DataObject" || clipName(f) == L"Ole Private Data"))
                continue;
            if (!backupFormat(f))
                return false;
            auto src = GetClipboardData(f);
            size_t n = src ? GlobalSize(src) : 0;
            if (!n || n > 64 * 1024 * 1024 - total)
                return false;
            total += n;
            auto dup = GlobalAlloc(GMEM_MOVEABLE, n);
            if (!dup)
                return false;
            blocks.emplace_back(f, dup);
            auto a = GlobalLock(src), b = GlobalLock(dup);
            if (a && b)
                memcpy(b, a, n);
            if (a)
                GlobalUnlock(src);
            if (b)
                GlobalUnlock(dup);
            if (!a || !b)
                return false;
        }
        return any_of(blocks.begin(), blocks.end(), [](const auto &it) { return primaryFormat(it.first); });
    }
    bool restore() {
        if (!EmptyClipboard())
            return false;
        bool ok = true;
        for (auto &[f, h] : blocks) {
            if (SetClipboardData(f, h))
                h = nullptr;
            else
                ok = false;
        }
        return ok;
    }
};
bool sensitiveSelection(const W &s) {
    for (auto marker : {L"sk-", L"ghp_", L"github_pat_", L"-----BEGIN ", L"Bearer ", L"AKIA", L"eyJ"}) {
        for (size_t pos = s.find(marker); pos != W::npos; pos = s.find(marker, pos + 1)) {
            if (pos && IsCharAlphaNumericW(s[pos - 1]))
                continue;
            size_t end = pos + wcslen(marker);
            while (end < s.size() &&
                   (IsCharAlphaNumericW(s[end]) || s[end] == L'-' || s[end] == L'_' || s[end] == L'.'))
                ++end;
            if (end - pos >= 18 ||
                (wstring_view(marker) == L"-----BEGIN " && s.find(L"PRIVATE KEY", pos) != W::npos))
                return true;
        }
    }
    return false;
}
bool autoCopySafe(const W &path, CONTROLTYPEID type) {
    auto exe = fs::path(path).filename().wstring();
    for (auto name :
         {L"windowsterminal.exe", L"conhost.exe", L"openconsole.exe", L"cmd.exe", L"powershell.exe",
          L"pwsh.exe", L"mintty.exe", L"wezterm-gui.exe", L"code.exe", L"explorer.exe"})
        if (exe == name)
            return false;
    return type == UIA_DocumentControlTypeId || type == UIA_TextControlTypeId ||
           type == UIA_CustomControlTypeId || type == UIA_PaneControlTypeId ||
           type == UIA_WindowControlTypeId;
}
W fallback(Job &j) {
    static std::mutex copying;
    std::lock_guard lock(copying);
    j.issue = j.rule.copy ? CaptureIssue::Busy : CaptureIssue::CopyDisabled;
    if (!current(j) || !j.rule.copy)
        return {};
    if (j.manual)
        for (int i = 0; i < 90 && (GetAsyncKeyState(VK_MENU) & 0x8000); ++i)
            Sleep(10);
    for (int k : {VK_CONTROL, VK_MENU, VK_SHIFT, VK_LWIN, VK_RWIN, VK_LBUTTON})
        if (GetAsyncKeyState(k) & 0x8000)
            return {};
    // A stalled owner can block the reader while it tries to replace the clipboard.
    auto owner = GetClipboardOwner();
    DWORD_PTR ack = 0;
    if (owner && !SendMessageTimeoutW(owner, WM_NULL, 0, 0, SMTO_ABORTIFHUNG | SMTO_BLOCK, 250, &ack))
        return {};
    for (int i = 0; !OpenClipboard(mainWin); ++i) {
        if (i >= 5 || !current(j))
            return {};
        Sleep(16);
    }
    ClipBackup backup;
    bool ok = false;
    try {
        ok = owner == GetClipboardOwner() && backup.save();
    } catch (...) {
        CloseClipboard();
        throw;
    }
    auto seq = GetClipboardSequenceNumber();
    CloseClipboard();
    if (!ok)
        j.issue = CaptureIssue::Clipboard;
    if (!ok || !current(j) || seq != GetClipboardSequenceNumber() || (GetAsyncKeyState(VK_LBUTTON) & 0x8000))
        return {};
    j.issue = CaptureIssue::NoText;
    INPUT in[4]{};
    for (int i = 0; i < 4; i++) {
        in[i].type = INPUT_KEYBOARD;
        in[i].ki.wVk = (i == 0 || i == 3) ? VK_CONTROL : 'C';
        in[i].ki.dwFlags = i > 1 ? KEYEVENTF_KEYUP : 0;
    }
    UINT sent = SendInput(4, in, sizeof(INPUT));
    if (sent != 4) {
        if (sent)
            SendInput(1, &in[3], sizeof(INPUT));
        return {};
    }
    // Give delayed clipboard providers time to finish. Stop if the user initiates a new copy.
    auto deadline = GetTickCount64() + 6000;
    while (GetTickCount64() < deadline) {
        Sleep(12);
        if (GetAsyncKeyState(VK_CONTROL) & 0x8000)
            return {};
        if (GetClipboardSequenceNumber() == seq || !OpenClipboard(mainWin))
            continue;
        if (!samePid(GetClipboardOwner(), j.src)) {
            CloseClipboard();
            return {};
        }
        W fresh = readClip();
        bool restored = backup.restore();
        CloseClipboard();
        if (!restored) {
            j.issue = CaptureIssue::Changed;
            return {};
        }
        return current(j) ? trim(fresh) : L"";
    }
    return {};
}
// An empty selection permits a bounded parent lookup. A range error stops it.
bool readSelection(IUIAutomationElement *e, Job &j) {
    ComPtr<IUIAutomationTextPattern> pat;
    ComPtr<IUIAutomationTextRangeArray> list;
    ComPtr<IUIAutomationTextRange> range;
    int count = 0;
    if (SUCCEEDED(e->GetCurrentPatternAs(UIA_TextPatternId, IID_PPV_ARGS(&pat))) && pat &&
        SUCCEEDED(pat->GetSelection(&list)) && list && SUCCEEDED(list->get_Length(&count)) && count == 1 &&
        SUCCEEDED(list->GetElement(0, &range)) && range) {
        W raw = rangeText(range.Get(), 12001);
        if (raw.size() > 12000) {
            j.issue = CaptureIssue::Limit;
            return false;
        }
        j.text = trim(raw);
        if (!j.text.empty() && j.rule.context && j.text.size() < 240 &&
            (j.manual || language(j.text) == Foreign)) {
            ComPtr<IUIAutomationTextRange> l, r;
            int moved = 0;
            if (SUCCEEDED(range->Clone(&l)) && SUCCEEDED(range->Clone(&r)) && l && r &&
                SUCCEEDED(l->MoveEndpointByRange(TextPatternRangeEndpoint_End, range.Get(),
                                                 TextPatternRangeEndpoint_Start)) &&
                SUCCEEDED(r->MoveEndpointByRange(TextPatternRangeEndpoint_Start, range.Get(),
                                                 TextPatternRangeEndpoint_End)) &&
                SUCCEEDED(l->MoveEndpointByUnit(TextPatternRangeEndpoint_Start, TextUnit_Character, -200,
                                                &moved)) &&
                SUCCEEDED(
                    r->MoveEndpointByUnit(TextPatternRangeEndpoint_End, TextUnit_Character, 200, &moved))) {
                auto before = rangeText(l.Get(), 201), after = rangeText(r.Get(), 201);
                if (before.size() <= 200 && after.size() <= 200)
                    j.context = sentence(before, raw, after);
            }
        }
    }
    if (count > 1) {
        if (count > 256) {
            j.issue = CaptureIssue::Limit;
            return false;
        }
        for (int i = 0; i < count; i++) {
            ComPtr<IUIAutomationTextRange> part;
            if (FAILED(list->GetElement(i, &part)) || !part)
                return false;
            auto snippet = trim(rangeText(part.Get(), 12001));
            if (snippet.empty())
                continue;
            if (!j.text.empty())
                j.text += L"\n";
            j.text += snippet;
            if (j.text.size() > 12000) {
                j.issue = CaptureIssue::Limit;
                return false;
            }
        }
    }
    return true;
}
bool documentCandidate(CONTROLTYPEID type) {
    return type == UIA_TextControlTypeId || type == UIA_CustomControlTypeId ||
           type == UIA_PaneControlTypeId || type == UIA_HyperlinkControlTypeId ||
           type == UIA_GroupControlTypeId || type == UIA_ImageControlTypeId ||
           type == UIA_ListItemControlTypeId;
}
// PDF viewers often focus a text fragment or link while the document owns the selection.
// Never search sibling documents, other tabs, or the entire desktop.
bool parentSelection(IUIAutomation *ui, IUIAutomationElement *focus, int pid, Job &j) {
    ComPtr<IUIAutomationTreeWalker> walker;
    if (FAILED(ui->get_RawViewWalker(&walker)) || !walker)
        return true;
    ComPtr<IUIAutomationElement> node = focus;
    for (int depth = 0; depth < 6 && current(j); ++depth) {
        ComPtr<IUIAutomationElement> parent;
        if (FAILED(walker->GetParentElement(node.Get(), &parent)) || !parent)
            break;
        int id = 0;
        CONTROLTYPEID kind = 0;
        if (FAILED(parent->get_CurrentProcessId(&id)) || id != pid ||
            FAILED(parent->get_CurrentControlType(&kind)) || kind == UIA_WindowControlTypeId ||
            kind == UIA_EditControlTypeId)
            break;
        BOOL secret = TRUE;
        if (FAILED(parent->get_CurrentIsPassword(&secret)) || secret) {
            j.issue = CaptureIssue::Protected;
            return false;
        }
        if (kind == UIA_DocumentControlTypeId)
            return readSelection(parent.Get(), j);
        node = std::move(parent);
    }
    return true;
}
bool obtain(Job &j) {
    j.issue = CaptureIssue::Blocked;
    if (!current(j))
        return false;
    ComPtr<IUIAutomation> ui;
    if (FAILED(CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&ui))))
        return false;
    ComPtr<IUIAutomationElement> e;
    if (FAILED(ui->GetFocusedElement(&e)) || !e)
        return false;
    BOOL secret = TRUE;
    j.issue = CaptureIssue::Protected;
    if (FAILED(e->get_CurrentIsPassword(&secret)) || secret)
        return false;
    j.issue = CaptureIssue::Blocked;
    int pid = 0;
    DWORD target = 0;
    GetWindowThreadProcessId(j.src, &target);
    if (FAILED(e->get_CurrentProcessId(&pid)) || !pid)
        return false;
    if (DWORD(pid) != target) {
        HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (!p)
            return false;
        wchar_t buf[2048];
        DWORD n = 2048;
        bool match = QueryFullProcessImageNameW(p, 0, buf, &n) && lower(W(buf, n)) == j.path;
        CloseHandle(p);
        if (!match)
            return false;
    }
    if (!current(j))
        return false;
    CONTROLTYPEID type = 0;
    e->get_CurrentControlType(&type);
    if (!readSelection(e.Get(), j))
        return false;
    if (j.text.empty() && current(j) && documentCandidate(type)) {
        if (!parentSelection(ui.Get(), e.Get(), pid, j))
            return false;
    }
    if (j.text.empty() && current(j)) {
        if (!j.manual && !autoCopySafe(j.path, type)) {
            j.issue = CaptureIssue::NoText;
            return false;
        }
        j.text = fallback(j);
    }
    if (j.text.size() > 12000) {
        j.issue = CaptureIssue::Limit;
        return false;
    }
    if (j.text.empty() || !current(j))
        return false;
    j.issue = CaptureIssue::None;
    return true;
}
string encodePixels(IWICImagingFactory *factory, IWICBitmapSource *src) {
    ComPtr<IWICBitmapEncoder> enc;
    ComPtr<IWICBitmapFrameEncode> frame;
    ComPtr<IStream> stream;
    if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) ||
        FAILED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) ||
        FAILED(enc->Initialize(stream.Get(), WICBitmapEncoderNoCache)) ||
        FAILED(enc->CreateNewFrame(&frame, nullptr)) || FAILED(frame->Initialize(nullptr)) ||
        FAILED(frame->WriteSource(src, nullptr)) || FAILED(frame->Commit()) || FAILED(enc->Commit()))
        return {};
    STATSTG info{};
    HGLOBAL h = nullptr;
    if (FAILED(stream->Stat(&info, STATFLAG_NONAME)) || info.cbSize.QuadPart > 14 * 1024 * 1024 ||
        FAILED(GetHGlobalFromStream(stream.Get(), &h)))
        return {};
    auto data = (BYTE *)GlobalLock(h);
    if (!data)
        return {};
    auto s = encode(data, info.cbSize.LowPart);
    GlobalUnlock(h);
    return s;
}
string png(HBITMAP bmp) {
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICBitmap> src;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&factory))) ||
        FAILED(factory->CreateBitmapFromHBITMAP(bmp, nullptr, WICBitmapIgnoreAlpha, &src)))
        return {};
    return encodePixels(factory.Get(), src.Get());
}
ComPtr<IWICBitmapSource> imageSource(const W &path, ComPtr<IWICImagingFactory> &f, UINT &w, UINT &h) {
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    UINT n = 0;
    GUID kind{};
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f))) ||
        FAILED(f->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                                            WICDecodeMetadataCacheOnDemand, &decoder)) ||
        FAILED(decoder->GetContainerFormat(&kind)) ||
        (kind != GUID_ContainerFormatPng && kind != GUID_ContainerFormatJpeg &&
         kind != GUID_ContainerFormatBmp && kind != GUID_ContainerFormatTiff) ||
        FAILED(decoder->GetFrameCount(&n)) || n != 1 || FAILED(decoder->GetFrame(0, &frame)) ||
        FAILED(frame->GetSize(&w, &h)) || !w || !h || uint64_t(w) * h > 80000000 || max(w, h) > 40000)
        return {};
    // Re-encode only pixels. Never send the path or file metadata.
    ComPtr<IWICBitmapSource> src = frame;
    ComPtr<IWICMetadataQueryReader> meta;
    if (SUCCEEDED(frame->GetMetadataQueryReader(&meta))) {
        PROPVARIANT v{};
        if (SUCCEEDED(meta->GetMetadataByName(
                kind == GUID_ContainerFormatJpeg ? L"/app1/ifd/{ushort=274}" : L"/ifd/{ushort=274}", &v)) &&
            v.vt == VT_UI2 && v.uiVal >= 2 && v.uiVal <= 8) {
            int rotation[] = {0, 0, 8, 2, 16, 9, 1, 17, 3};
            ComPtr<IWICBitmapFlipRotator> rotate;
            if (SUCCEEDED(f->CreateBitmapFlipRotator(&rotate)) &&
                SUCCEEDED(rotate->Initialize(src.Get(), (WICBitmapTransformOptions)rotation[v.uiVal]))) {
                src = rotate;
                src->GetSize(&w, &h);
            }
        }
        PropVariantClear(&v);
    }
    return src;
}
string wholeImage(const W &path) {
    ComPtr<IWICImagingFactory> f;
    UINT w = 0, h = 0;
    auto src = imageSource(path, f, w, h);
    if (!src) return {};
    for (UINT cap : {3200u, 2100u, 1450u}) {
        ComPtr<IWICBitmapSource> scaled = src;
        if (max(w, h) > cap) {
            ComPtr<IWICBitmapScaler> scaler;
            if (FAILED(f->CreateBitmapScaler(&scaler)) ||
                FAILED(scaler->Initialize(src.Get(), max(1u, w * cap / max(w, h)),
                                          max(1u, h * cap / max(w, h)), WICBitmapInterpolationModeFant)))
                return {};
            scaled = scaler;
        }
        ComPtr<IWICFormatConverter> fmt;
        if (FAILED(f->CreateFormatConverter(&fmt)) ||
            FAILED(fmt->Initialize(scaled.Get(), GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone,
                                   nullptr, 0, WICBitmapPaletteTypeCustom)))
            return {};
        auto bytes = encodePixels(f.Get(), fmt.Get());
        if (!bytes.empty())
            return bytes;
    }
    return {};
}
HBITMAP grab(RECT r) {
    int w = r.right - r.left, h = r.bottom - r.top;
    if (w < 4 || h < 4 || 1LL * w * h > 16000000)
        return nullptr;
    HDC screen = GetDC(nullptr), mem = CreateCompatibleDC(screen);
    HBITMAP b = CreateCompatibleBitmap(screen, w, h);
    auto old = SelectObject(mem, b);
    BOOL ok = BitBlt(mem, 0, 0, w, h, screen, r.left, r.top, SRCCOPY | CAPTUREBLT);
    SelectObject(mem, old);
    DeleteDC(mem);
    ReleaseDC(nullptr, screen);
    if (!ok) {
        DeleteObject(b);
        return nullptr;
    }
    return b;
}
