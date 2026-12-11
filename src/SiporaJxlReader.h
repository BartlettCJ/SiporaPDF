/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

#pragma once

namespace jxl {

Gdiplus::Bitmap* ImageFromData(const ByteSlice& data);
Size SizeFromData(const ByteSlice& data);

} // namespace jxl
