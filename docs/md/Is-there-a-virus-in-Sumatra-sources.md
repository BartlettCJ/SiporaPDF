# Checking release files

Compare the SHA-256 of your downloaded archive with the checksum published for that exact SiporaPDF release:

```powershell
Get-FileHash -Algorithm SHA256 -LiteralPath .\SiporaPDF.zip
```

A matching checksum verifies that the bytes match the published artifact. The [corresponding source](Source-code-downloads.md) identifies the revision for that build. If a security product flags a file, record the release, hash and detection name in your report.
