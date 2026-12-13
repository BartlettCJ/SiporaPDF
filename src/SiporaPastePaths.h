/* License: Simplified BSD (see COPYING.BSD) */

// File paths in text pasted from the clipboard.

// the most non-blank lines of pasted text that are opened as file paths
constexpr int kMaxPastedPaths = 20;

// Converts one line of pasted text to an absolute path with backslashes, or returns nullptr. Accepts a path with a
// drive letter (C:\dir\file or C:/dir/file), a UNC path (\\server\share\file) and a file: URL, which is
// percent-decoded. Surrounding whitespace and one pair of surrounding double quotes are ignored. Does not check
// whether the file exists.
TempStr PastedLineToPathTemp(const char* line);

// Appends the files named by text to paths and returns true when every non-blank line converts with
// PastedLineToPathTemp() and names an existing file (not a folder), and there are 1 to kMaxPastedPaths such lines.
// Otherwise returns false and leaves paths unchanged.
bool ParsePastedFilePaths(const char* text, StrVec& paths);
