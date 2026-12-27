#pragma once
#include <shobjidl.h>
void tip(const W &s);
namespace album {
constexpr UINT ready = WM_APP + 33;
struct Slide {
    W file;
    vector<BYTE> pixels;
    UINT width = 0, height = 0;
};
Slide current;
unsigned generation = 0;
bool loading = false;

// The album only decodes local thumbnails. It never calls the translation pipeline.
bool decode(const W &path, Slide &out) {
    ComPtr<IWICImagingFactory> f;
    UINT w = 0, h = 0;
    auto src = imageSource(path, f, w, h);
    if (!src) return false;
    if (max(w, h) > 768) {
        auto longEdge = max(w, h);
        w = max(1u, w * 768 / longEdge);
        h = max(1u, h * 768 / longEdge);
        ComPtr<IWICBitmapScaler> scaler;
        if (FAILED(f->CreateBitmapScaler(&scaler)) ||
            FAILED(scaler->Initialize(src.Get(), w, h, WICBitmapInterpolationModeFant))) return false;
        src = scaler;
    }
    ComPtr<IWICFormatConverter> fmt;
    if (FAILED(f->CreateFormatConverter(&fmt)) ||
        FAILED(fmt->Initialize(src.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone,
                               nullptr, 0, WICBitmapPaletteTypeCustom))) return false;
    vector<BYTE> bytes(w * h * 4);
    if (FAILED(fmt->CopyPixels(nullptr, w * 4, DWORD(bytes.size()), bytes.data()))) return false;
    out = {path, std::move(bytes), w, h};
    return true;
}
void nextSlide(const W &folder, const W &previous, Slide &out) {
    vector<W> files;
    for (auto &entry : fs::directory_iterator(folder, fs::directory_options::skip_permission_denied)) {
        auto ext = lower(entry.path().extension().wstring());
        if (ext != L".jpg" && ext != L".jpeg" && ext != L".png" && ext != L".bmp" &&
            ext != L".tif" && ext != L".tiff") continue;
        auto attr = GetFileAttributesW(entry.path().c_str());
        if (attr & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_OFFLINE)) continue;
        files.push_back(entry.path().wstring());
        if (files.size() == 2000) break;
    }
    sort(files.begin(), files.end());
    auto start = upper_bound(files.begin(), files.end(), previous) - files.begin();
    for (size_t i = 0; i < files.size(); ++i)
        if (decode(files[(start + i) % files.size()], out)) return;
}
void reset() {
    ++generation;
    loading = false;
    current = {};
}
bool localFolder(const W &folder) {
    if (folder.size() < 3 || folder[1] != L':' || folder[2] != L'\\') return false;
    auto type = GetDriveTypeW(folder.substr(0,3).c_str());
    return type == DRIVE_FIXED || type == DRIVE_REMOVABLE || type == DRIVE_RAMDISK;
}
void advance(bool notify = false) {
    if (loading || cfg.album.empty() || !cfg.frame) return;
    loading = true;
    auto id = ++generation;
    thread([dir = cfg.album, previous = current.file, id, notify, owner = mainWin] {
        Apartment apt;
        auto slide = make_unique<Slide>();
        try { if (localFolder(dir)) nextSlide(dir, previous, *slide); } catch (...) {}
        if (PostMessageW(owner, ready, (WPARAM(id) << 1) | notify, (LPARAM)slide.get())) slide.release();
    }).detach();
}
void accept(WPARAM token, LPARAM data) {
    unique_ptr<Slide> slide(reinterpret_cast<Slide *>(data));
    if (token >> 1 != generation) return;
    loading = false;
    current = std::move(*slide);
    if (current.pixels.empty() && (token & 1)) tip(L"相册中没有可读图片，暂用内置头像。");
    InvalidateRect(bar, nullptr, FALSE);
}
W chooseFolder() {
    ComPtr<IFileOpenDialog> picker;
    ComPtr<IShellItem> item;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&picker)))) return {};
    picker->SetTitle(L"选择轮播文件夹 · 仅读取当前文件夹中的图片");
    picker->SetOptions(FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_DONTADDTORECENT);
    PWSTR path = nullptr;
    if (FAILED(picker->Show(mainWin)) || FAILED(picker->GetResult(&item)) ||
        FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) return {};
    W folder(path);
    CoTaskMemFree(path);
    if (!localFolder(folder)) {
        tip(L"请选择本机硬盘或移动盘上的图片文件夹。");
        return {};
    }
    return folder;
}
void paint(Glass &g, float x, float side, const hud::Frame &halo, bool hot) {
    ComPtr<ID2D1Bitmap> bitmap;
    if (!current.pixels.empty()) {
        auto props = BitmapProperties(PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
        g.d->CreateBitmap(SizeU(current.width, current.height), current.pixels.data(), current.width * 4, props, &bitmap);
    }
    if (!bitmap) {
        if (auto pixels = galleryPixels(cfg.portrait))
            g.d->CreateBitmapFromWicBitmap(pixels, nullptr, &bitmap);
    }
    g.box(x, 0, side, side, 16, outline);
    if (bitmap) {
        auto sz = bitmap->GetSize();
        float zoom = (side - 8) / max(sz.width, sz.height);
        auto w = zoom * sz.width, h = zoom * sz.height, cx = x + side/2, cy = side/2;
        ComPtr<ID2D1BitmapBrush> brush;
        if (SUCCEEDED(g.d->CreateBitmapBrush(bitmap.Get(), &brush))) {
            brush->SetTransform(Matrix3x2F::Scale(zoom, zoom) * Matrix3x2F::Translation(cx-w/2, cy-h/2));
            auto curve = min(12.f, min(w, h)/2);
            g.d->FillRoundedRectangle(RoundedRect(RectF(cx-w/2, cy-h/2, cx+w/2, cy+h/2), curve, curve), brush.Get());
        }
    }
    g.pen->SetColor(ColorF(hot ? 0xffffff : halo.light));
    g.d->DrawRoundedRectangle(RoundedRect(RectF(x+2, 2, x+side-2, side-2), 14, 14), g.pen.Get(), 2);
}
} // namespace album
