/* SiporaPDF reading state of documents open in several views. License: GPLv3. */
#pragma once

// A document can be open in several windows or tabs at different places. Its
// FileState (used when it is opened again from the history) takes the place of
// the view used most recently. Views get a stamp from one counter whenever they
// are used; FileStateWriters remembers, per FileState path, the stamp of the
// view that last wrote it, and a view with an older stamp does not overwrite it.
struct FileStateWriters {
    StrVec paths;
    Vec<u64> stamps;

    // true if a view with use stamp `stamp` may write the FileState of `path`;
    // that view then becomes its last writer
    bool Claim(const char* path, u64 stamp) {
        int idx = paths.FindI(path);
        if (idx < 0) {
            paths.Append(path);
            stamps.Append(stamp);
            return true;
        }
        if (stamp < stamps[idx]) {
            return false;
        }
        stamps[idx] = stamp;
        return true;
    }
};
