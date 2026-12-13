# Installer command-line arguments

Run the installer supplied with your release, for example `SiporaPDF-v1.023-64-install.exe` for x64. Started without arguments, the installer window offers an installation for all users in `%ProgramFiles%\SiporaPDF`, or keeps an existing installation for the current user only where it is. With command-line arguments, setup installs for the current user in `%LOCALAPPDATA%\Programs\SiporaPDF` unless you pass `-all-users`. The installer uses an empty folder or the existing SiporaPDF installation for that scope.

- `-s` or `-silent` runs setup without the installer window.
- `-d <directory>` or `-install-dir <directory>` selects a per-user installation folder.
- `-all-users` installs to `%ProgramFiles%\SiporaPDF` and requires administrator access.
- `-log` writes a setup log under `%TEMP%\SiporaPDF-setup-{id}\SiporaPDF-setup.log`.
- `-help` shows installer usage.

Use `-x` to extract the bundled `libmupdf.dll`. The destination must be empty. Without `-d`, extraction uses the current directory.

```bat
SiporaPDF-v1.023-64-install.exe -x -d "C:\Apps\SiporaPDF-payload"
```

Keep the installed `SiporaPDF.exe` and `libmupdf.dll` from the same build together. See [Failed to load libmupdf.dll](Failed-to-load-libmupdf.md) for DLL loading errors.

See [Removing SiporaPDF](Uninstalling-SumatraPDF.md) for uninstall options and [Command-line arguments](Command-line-arguments.md) for the standalone portable viewer.
