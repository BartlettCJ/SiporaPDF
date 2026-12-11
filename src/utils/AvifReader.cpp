/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

#include "utils/BaseUtil.h"
#include "utils/AvifReader.h"

#include "heic.h"

Size HeifSizeFromData(const ByteSlice& d) {
    heic_ctx* ctx = heic_ctx_new(nullptr, nullptr, nullptr, nullptr);
    if (!ctx) {
        return {};
    }
    defer {
        heic_ctx_free(ctx);
    };
    heic_doc* doc = heic_doc_open(ctx, d.data(), d.size());
    if (!doc) {
        return {};
    }
    defer {
        heic_doc_close(doc);
    };

    heic_image_info info{};
    if (heic_doc_info(doc, &info) != 0) {
        return {};
    }
    return Size((int)info.width, (int)info.height);
}

Gdiplus::Bitmap* HeifImageFromData(const ByteSlice& d) {
    heic_ctx* ctx = heic_ctx_new(nullptr, nullptr, nullptr, nullptr);
    if (!ctx) {
        return nullptr;
    }
    defer {
        heic_ctx_free(ctx);
    };
    heic_doc* doc = heic_doc_open(ctx, d.data(), d.size());
    if (!doc) {
        return nullptr;
    }
    defer {
        heic_doc_close(doc);
    };

    // GDI+ stores straight-alpha ARGB as BGRA bytes.
    heic_image* img = heic_doc_decode(doc, HEIC_FORMAT_BGRA);
    if (!img) {
        return nullptr;
    }
    defer {
        heic_image_destroy(ctx, img);
    };

    int width = (int)img->width;
    int height = (int)img->height;
    auto bmp = new Gdiplus::Bitmap(width, height, PixelFormat32bppARGB);
    Gdiplus::Rect rect(0, 0, width, height);
    Gdiplus::BitmapData bits;
    if (bmp->LockBits(&rect, Gdiplus::ImageLockModeWrite, PixelFormat32bppARGB, &bits) != Gdiplus::Ok) {
        delete bmp;
        return nullptr;
    }
    auto src = img->data;
    auto dst = (u8*)bits.Scan0;
    size_t rowBytes = (size_t)width * 4;
    for (int y = 0; y < height; y++) {
        memcpy(dst, src, rowBytes);
        src += img->stride;
        dst += bits.Stride;
    }
    if (bmp->UnlockBits(&bits) != Gdiplus::Ok) {
        delete bmp;
        return nullptr;
    }
    return bmp;
}
