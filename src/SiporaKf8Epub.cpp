/* License: Simplified BSD (see COPYING.BSD) */

// Opens Kindle KF8 books with MuPDF's EPUB reader, through a directory
// archive that serves the entries rebuilt by SiporaKf8.cpp.

#include <mupdf/fitz.h>
#include <mupdf/pdf.h>

#include "utils/BaseUtil.h"

#include "utils/WinUtil.h"

#include "wingui/UIModels.h"

#include "Annotation.h"
#include "DocProperties.h"
#include "DocController.h"
#include "EngineBase.h"
#include "EngineMupdf.h"
#include "EngineAll.h"
#include "SiporaKf8.h"
#include "SiporaOpenError.h"
#include "Translations.h"

#include "utils/Log.h"

struct Kf8Archive {
    fz_archive super;
    Kf8Book* book;
};

static Kf8Book* ArchiveBook(fz_archive* arch) {
    return ((Kf8Archive*)arch)->book;
}

static void Kf8DropArchive(fz_context*, fz_archive* arch) {
    Kf8DeleteBook(ArchiveBook(arch));
}

static int Kf8CountEntries(fz_context*, fz_archive* arch) {
    return Kf8EntryCount(ArchiveBook(arch));
}

static const char* Kf8ListEntry(fz_context*, fz_archive* arch, int idx) {
    return Kf8EntryName(ArchiveBook(arch), idx);
}

static int Kf8HasEntry(fz_context*, fz_archive* arch, const char* name) {
    return Kf8FindEntry(ArchiveBook(arch), name) >= 0;
}

static fz_buffer* Kf8ReadArchiveEntry(fz_context* ctx, fz_archive* arch, const char* name) {
    Kf8Book* book = ArchiveBook(arch);
    int idx = Kf8FindEntry(book, name);
    ByteSlice data;
    if (idx < 0 || !Kf8ReadEntry(book, idx, &data)) {
        return nullptr;
    }
    fz_buffer* buf = nullptr;
    fz_var(buf);
    fz_try(ctx) {
        buf = fz_new_buffer_from_copied_data(ctx, data.data(), data.size());
    }
    fz_always(ctx) {
        free(data.data());
    }
    fz_catch(ctx) {
        fz_rethrow(ctx);
    }
    return buf;
}

static fz_stream* Kf8OpenArchiveEntry(fz_context* ctx, fz_archive* arch, const char* name) {
    fz_buffer* buf = Kf8ReadArchiveEntry(ctx, arch, name);
    if (!buf) {
        return nullptr;
    }
    fz_stream* stm = nullptr;
    fz_var(stm);
    fz_try(ctx) {
        stm = fz_open_buffer(ctx, buf);
    }
    fz_always(ctx) {
        fz_drop_buffer(ctx, buf);
    }
    fz_catch(ctx) {
        fz_rethrow(ctx);
    }
    return stm;
}

static bool OpenKf8(fz_context* ctx, const char* path, EngineMupdfSource* src) {
    Kf8Status status = Kf8Status::NotKf8;
    Kf8Book* book = Kf8OpenBook(path, &status);
    if (!book) {
        return false;
    }
    Kf8Archive* arch = nullptr;
    fz_var(arch);
    fz_try(ctx) {
        arch = fz_new_derived_archive(ctx, nullptr, Kf8Archive);
    }
    fz_catch(ctx) {
        fz_report_error(ctx);
        Kf8DeleteBook(book);
        return false;
    }
    arch->book = book;
    arch->super.format = "kf8";
    arch->super.drop_archive = Kf8DropArchive;
    arch->super.count_entries = Kf8CountEntries;
    arch->super.list_entry = Kf8ListEntry;
    arch->super.has_entry = Kf8HasEntry;
    arch->super.read_entry = Kf8ReadArchiveEntry;
    arch->super.open_entry = Kf8OpenArchiveEntry;
    logf("kf8: rebuilt %d parts%s\n", Kf8PartCount(book), Kf8IsFixedLayout(book) ? ", fixed layout" : "");
    src->dir = &arch->super;
    src->nameHint = "kindle.epub";
    return true;
}

// Translated where it is shown (SumatraPDF.cpp).
static const char* kDrmMessage = _TRN("This Kindle book is protected by DRM.");

EngineBase* CreateEngineMupdfFromKf8(const char* path, int displayDPI, PasswordUI* pwdUI, bool* isDrm) {
    *isDrm = false;
    Kf8Status status = Kf8ProbeFile(path);
    if (status == Kf8Status::Drm) {
        logf("kf8: '%s' is protected by DRM\n", path);
        SetOpenFailureReason(path, kDrmMessage);
        *isDrm = true;
        return nullptr;
    }
    if (status != Kf8Status::Ok) {
        return nullptr;
    }
    EngineMupdf* engine = new EngineMupdf();
    engine->displayDPI = displayDPI < 70 ? 96 : displayDPI;
    if (!engine->LoadWithOpener(path, OpenKf8, pwdUI)) {
        logf("kf8: falling back to the MOBI reader for '%s'\n", path);
        SafeEngineRelease(&engine);
        return nullptr;
    }
    logf("kf8: opened '%s', %d pages\n", path, engine->PageCount());
    return engine;
}
