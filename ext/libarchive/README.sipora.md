# libarchive 3.8.11 RAR 5 reader

Source: [official v3.8.11 release](https://github.com/libarchive/libarchive/releases/tag/v3.8.11).
Release archive SHA-256: `900fe9fc7237c2b04f090f3c3648de8fe597525771f5035016537ce2d667d12b`.

Files taken from the release:

- `COPYING`
- `archive.h`, `archive_private.h`, `archive_check_magic.c`, `archive_crc32.c`, `archive_util.c`, `archive_virtual.c`
- `archive_read.c`, `archive_read_private.h`, `archive_read_open_memory.c`, `archive_read_support_format_rar5.c`
- `archive_entry.c`, `archive_entry.h`, `archive_entry_locale.h`, `archive_entry_private.h`, `archive_acl_private.h`
- `archive_string.c`, `archive_string.h`, `archive_string_composition.h`, `archive_string_sprintf.c`
- `archive_platform.h`, `archive_platform_stat.h`, `archive_windows.h`, `archive_integer.h`, `archive_endian.h`, `archive_time.c`, `archive_time_private.h`
- `archive_ppmd7_private.h`, `archive_ppmd_private.h` (reader header dependencies)
- `archive_blake2.h`, `archive_blake2_impl.h`, `archive_blake2s_ref.c`, `archive_blake2sp_ref.c`

The Windows `config.h` selects the standalone build. Local guards exclude the ACL, xattr and sparse entry APIs and the temporary-file utility. The diagnostic paths use the Windows CRT's `_write`. The RAR 5 reader requires a verified end-of-archive header, finalizes checksums for stored entries and honors a present CRC with value zero. The viewer passes either its file or memory-backed stream to the same read callbacks and never extracts to disk.

The reader handles stored and compressed entries, including solid streams. It lacks decryption for RAR 5 headers and data. The viewer requires the RAR 5 signature at offset zero, reads from one input stream, and skips links and directories. Opening a volume does not locate sibling volume files. The reader limits the compression dictionary to 64 MiB.
