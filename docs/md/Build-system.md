# Build system

Build the Windows x64 viewer with Visual Studio 2022, the C++ build tools and the Windows SDK. Open `vs2022/SumatraPDF.sln`, select `Release | x64` and build the `SumatraPDF` project. From a Visual Studio developer prompt, run:

```bat
msbuild vs2022\SumatraPDF.sln /t:SumatraPDF /p:Configuration=Release /p:Platform=x64
```

The standalone viewer is built as `out/rel64/SumatraPDF.exe`. The portable package can name it `SiporaPDF.exe`. The solution also contains a DLL-based viewer target for installer packaging.

## Build the manual

The viewer embeds the checked-in `docs/manual.dat`. After editing `docs/md`, run the following from the source root with Python and `markdown-it-py` 4.2.0 available locally:

```bat
python sipora/tools/build_manual.py
python sipora/tools/build_manual.py --check
```

The first command updates the archive and writes the same files to `out/manual-site`, or to the folder supplied with `--output`. Choose an empty folder if a previous site contains obsolete pages. The second command checks links and compares the archive bytes without writing files. Ordinary viewer builds use MSBuild and the checked-in archive.

The checked-in Visual Studio projects come from `premake5.lua` and `premake5.files.lua`. Regenerate the projects if those definitions change.
