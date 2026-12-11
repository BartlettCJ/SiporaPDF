# Installer command-line arguments

The portable viewer runs directly from the extracted release ZIP. See [Command-line arguments](Command-line-arguments.md). The current source build leaves installer and uninstaller execution disabled.

A DLL-based build containing an installer payload can extract it with `-x`. Add `-d <directory>` to specify the destination. For example:

```bat
SiporaPDF-install.exe -x -d "C:\Apps\SiporaPDF"
```

On 64-bit Windows, use the x64 package for this release. Keep the viewer and its extracted DLLs from the same build together. See [Failed to load libmupdf.dll](Failed-to-load-libmupdf.md) if the rendering library cannot be loaded.
