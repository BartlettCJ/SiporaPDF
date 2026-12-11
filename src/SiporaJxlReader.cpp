/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

#include "utils/BaseUtil.h"
#include "SiporaJxlReader.h"

#include <jxl.h>
#include <memory>

namespace jxl {
namespace {

constexpr int kBytesPerPixel = 4;
constexpr auto kFormat = JXLDEC_FORMAT_RGBA32;

struct Document {
    jxl_ctx* context = nullptr;
    jxl_doc* document = nullptr;

    ~Document() {
        if (document) {
            jxl_doc_close(document);
        }
        if (context) {
            jxl_ctx_free(context);
        }
    }

    Size Open(const ByteSlice& data) {
        if (data.empty()) {
            return {};
        }
        context = jxl_ctx_new(nullptr, nullptr, nullptr, nullptr);
        if (!context) {
            return {};
        }
        jxl_ctx_set_bgr(context, 1);
        // GDI+ expects sRGB samples. Linear-light output renders too dark.
        jxl_ctx_set_srgb_output(context, 1);
        document = jxl_doc_open(context, data.data(), data.size());
        jxl_render_info info{};
        if (!document || jxl_frame_render_info(document, 0, kFormat, &info) != 0 ||
            info.width <= 0 || info.height <= 0 || info.width > INT_MAX / kBytesPerPixel) {
            return {};
        }
        return {info.width, info.height};
    }
};

} // namespace

Gdiplus::Bitmap* ImageFromData(const ByteSlice& data) {
    Document jxl;
    const Size size = jxl.Open(data);
    if (size.IsEmpty()) {
        return nullptr;
    }
    std::unique_ptr<Gdiplus::Bitmap> bitmap(new Gdiplus::Bitmap(size.dx, size.dy, PixelFormat32bppARGB));
    if (!bitmap || bitmap->GetLastStatus() != Gdiplus::Ok) {
        return nullptr;
    }
    Gdiplus::Rect rect(0, 0, size.dx, size.dy);
    Gdiplus::BitmapData bits{};
    if (bitmap->LockBits(&rect, Gdiplus::ImageLockModeWrite, PixelFormat32bppARGB, &bits) != Gdiplus::Ok) {
        return nullptr;
    }
    bool ok = bits.Scan0 && bits.Stride >= size.dx * kBytesPerPixel &&
              jxl_frame_render_into(jxl.document, 0, kFormat, (u8*)bits.Scan0, bits.Stride) == 0;
    if (bitmap->UnlockBits(&bits) != Gdiplus::Ok || !ok) {
        return nullptr;
    }
    return bitmap.release();
}

Size SizeFromData(const ByteSlice& data) {
    Document jxl;
    return jxl.Open(data);
}

} // namespace jxl
