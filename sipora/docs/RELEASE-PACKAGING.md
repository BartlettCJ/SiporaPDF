# Packaging a Windows x64 release

Build the intended release commit in a clean checkout with Visual Studio 2022 Build Tools and the Windows SDK. From the repository root, the solution builds the portable viewer, installer and installer DLL in `out/rel64`.

```powershell
MSBuild.exe vs2022/SumatraPDF.sln '/t:SumatraPDF;SumatraPDF-dll' /p:Configuration=Release /p:Platform=x64
python sipora/tools/make_release.py
```

The packaging tool creates `Release/v<version>` beside the primary checkout. Pass `--output-dir` with a new directory for a dry run. Pass `--build-dir` when the build output for this commit is in a different directory. The tool audits version resources, embedded notices, the installer DLL and local path or account-name fragments before writing the four release files. Use `--forbid` to add private strings from the build machine when packaging on another machine.

## Corresponding Source

The `-source.zip` is a Git archive of the release commit. It includes the application, libraries, checked-in build projects and licence texts. The same MSBuild command works from the archive's extracted top-level directory, including when building with modified library sources to relink the application.

The statically linked LGPL libraries include CHMLib 0.40a (`ext/CHMLib`) and unarr (vendored trunk snapshot, `ext/unarr`). Releases built with libheif also include its statically linked LGPL code (`ext/libheif`, version 1.21.2 at snapshot `62f1b8c76ed4d8305071fdacbe74ef9717bacac5`). See the archive’s `ext/versions.txt` and [third-party notices](../THIRD-PARTY-NOTICES.md) for the inventory, terms and licence texts for that release.
