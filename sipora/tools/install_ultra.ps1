<#
.SYNOPSIS
Installs a local SiporaPDF build and its per-user Start menu shortcut.
.PARAMETER SourceBinary
Defaults to out\rel64\SumatraPDF.exe in the checkout.
.PARAMETER InstallDirectory
Defaults to Programs\SumatraPDF Ultra under LOCALAPPDATA.
.EXAMPLE
.\sipora\tools\install_ultra.ps1 -WhatIf
#>
[CmdletBinding(SupportsShouldProcess)]
param(
    [string]$SourceBinary,
    [string]$InstallDirectory = (Join-Path $env:LOCALAPPDATA 'Programs\SumatraPDF Ultra')
)

$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
if (!$SourceBinary) {
    $SourceBinary = Join-Path $repoRoot 'out\rel64\SumatraPDF.exe'
}
$sourceIcon = Join-Path $repoRoot 'gfx\SiporaPDF.ico'
$installDirectory = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($InstallDirectory)
$installBinary = Join-Path $installDirectory 'SiporaPDF.exe'
$installIcon = Join-Path $installDirectory 'SiporaPDF.ico'
$startMenuDirectory = [Environment]::GetFolderPath('Programs')
$shortcutPath = Join-Path $startMenuDirectory 'SiporaPDF.lnk'
$legacyShortcutPath = Join-Path $startMenuDirectory 'SumatraPDF Ultra.lnk'

if (!(Test-Path -LiteralPath $sourceBinary -PathType Leaf) -or
    (Get-Item -LiteralPath $sourceBinary).Length -lt 10000000) {
    throw 'The release build is missing or incomplete.'
}
if (!(Test-Path -LiteralPath $sourceIcon -PathType Leaf)) {
    throw 'The SiporaPDF icon is missing from the checkout.'
}
if (!$PSCmdlet.ShouldProcess($installDirectory, 'Install the local build and update the per-user Start menu shortcut')) {
    return
}
New-Item -ItemType Directory -Force -Path $installDirectory | Out-Null
Copy-Item -LiteralPath $sourceIcon -Destination $installIcon

if (-not ('SiporaShortcutIdentity' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Runtime.InteropServices.ComTypes;

public static class SiporaShortcutIdentity
{
    [StructLayout(LayoutKind.Sequential)]
    private struct PropertyKey { public Guid Format; public uint Id; }

    [StructLayout(LayoutKind.Sequential)]
    private struct PropVariant
    {
        public ushort Type, Reserved1, Reserved2, Reserved3;
        public IntPtr String, Reserved4;
    }

    [ComImport, Guid("886D8EEB-8CF2-4446-8D02-CDBA1DBDCF99"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    private interface IPropertyStore
    {
        void GetCount(out uint count);
        void GetAt(uint index, out PropertyKey key);
        void GetValue(ref PropertyKey key, out PropVariant value);
        void SetValue(ref PropertyKey key, ref PropVariant value);
        void Commit();
    }

    [DllImport("shell32.dll", CharSet = CharSet.Unicode)]
    private static extern void SHChangeNotify(int eventId, uint flags, string item, IntPtr secondItem);

    public static void Set(string shortcutPath, string id)
    {
        var link = Activator.CreateInstance(Type.GetTypeFromCLSID(new Guid("00021401-0000-0000-C000-000000000046")));
        var value = new PropVariant { Type = 31, String = Marshal.StringToCoTaskMemUni(id) }; // VT_LPWSTR
        try
        {
            var file = (IPersistFile)link;
            file.Load(shortcutPath, 2); // STGM_READWRITE
            var key = new PropertyKey { Format = new Guid("9F4C2855-9F79-4B39-A8D0-E1D42DE1D5F3"), Id = 5 };
            var store = (IPropertyStore)link;
            store.SetValue(ref key, ref value);
            store.Commit();
            file.Save(shortcutPath, true);
        }
        finally
        {
            Marshal.FreeCoTaskMem(value.String);
            Marshal.FinalReleaseComObject(link);
        }
        // SHCNE_UPDATEITEM with SHCNF_PATHW.
        SHChangeNotify(0x2000, 0x0005, shortcutPath, IntPtr.Zero);
    }
}
'@
}

$sourceHash = Get-FileHash -Algorithm SHA256 -LiteralPath $sourceBinary
$installedExists = Test-Path -LiteralPath $installBinary
if (!$installedExists -or (Get-FileHash -Algorithm SHA256 -LiteralPath $installBinary).Hash -ne $sourceHash.Hash) {
    $stageName = 'SiporaPDF-' + [guid]::NewGuid().ToString('N') + '.exe'
    $stageFile = Join-Path $installDirectory $stageName
    Copy-Item -LiteralPath $sourceBinary -Destination $stageFile
    $stagedHash = Get-FileHash -Algorithm SHA256 -LiteralPath $stageFile
    if ($sourceHash.Hash -ne $stagedHash.Hash) {
        throw 'The staged copy does not match the release build.'
    }
    if ($installedExists) {
        $backup = Join-Path $installDirectory ('Previous-' + [guid]::NewGuid().ToString('N') + '.exe')
        try {
            [System.IO.File]::Replace($stageFile, $installBinary, $backup)
        } catch {
            # A running Windows image can block replacement while still allowing a
            # same-directory rename. Keep its mapped image available as the backup.
            $installRoot = (Get-Item -LiteralPath $installDirectory).FullName
            foreach ($candidate in @($stageFile, $installBinary, $backup)) {
                if ([IO.Path]::GetDirectoryName([IO.Path]::GetFullPath($candidate)) -ne $installRoot) {
                    throw 'The update paths must stay in the installation directory.'
                }
            }
            if (!(Test-Path -LiteralPath $stageFile) -or !(Test-Path -LiteralPath $installBinary) -or
                (Test-Path -LiteralPath $backup)) {
                throw
            }
            [System.IO.File]::Move($installBinary, $backup)
            try {
                [System.IO.File]::Move($stageFile, $installBinary)
            } catch {
                [System.IO.File]::Move($backup, $installBinary)
                throw
            }
        }
    } else {
        [System.IO.File]::Move($stageFile, $installBinary)
    }
}

$shell = New-Object -ComObject WScript.Shell
if ((Test-Path -LiteralPath $legacyShortcutPath) -and !(Test-Path -LiteralPath $shortcutPath)) {
    $oldShortcut = $shell.CreateShortcut($legacyShortcutPath)
    if ($oldShortcut.TargetPath -eq (Join-Path $installDirectory 'SumatraPDFUltra.exe')) {
        [System.IO.File]::Move($legacyShortcutPath, $shortcutPath)
    }
}
$shortcut = $shell.CreateShortcut($shortcutPath)
$shortcut.TargetPath = $installBinary
$shortcut.WorkingDirectory = $installDirectory
$shortcut.Description = 'SiporaPDF, an unofficial fork of SumatraPDF'
$shortcut.IconLocation = $installIcon + ',0'
$shortcut.Save()
[SiporaShortcutIdentity]::Set($shortcutPath, 'SiporaPDF.Desktop')

$verifiedShortcut = $shell.CreateShortcut($shortcutPath)
if ($verifiedShortcut.TargetPath -ne $installBinary -or $verifiedShortcut.IconLocation -ne "$installIcon,0") {
    throw 'The Start menu shortcut has an unexpected executable target or icon.'
}
$installedHash = Get-FileHash -Algorithm SHA256 -LiteralPath $installBinary
if ($installedHash.Hash -ne $sourceHash.Hash) {
    throw 'The installed executable does not match the verified build.'
}
[PSCustomObject]@{ Executable = $installBinary; StartMenu = $shortcutPath; SHA256 = $sourceHash.Hash }
