# Parity record: files (the file layer, the archives, the disc)

## Scope

The engine's file layer (mgCore): path rules, the package manager, the file
stream and the Z: cache, as ported to `src/vfs`; the readers of the data
formats that layer opens (the `.mgf` archives) and of the disc itself
(XDVDFS, the XBE certificate); and OpenMA's own game data source handling.

Original address ranges (all addresses are the retail XBE's, as converted by
`tools/re/xbe2pe.py`; names from `local/re/names/_merged.tsv`):

| Range | Contents |
| --- | --- |
| 0x0001f650-0x00021160 | FileManager (packages, hash map, directory tree) |
| 0x00021160-0x00021d00 | FileCache (the Z: cache) |
| 0x00024240-0x00026a10 | StreamIO, the content cache, File:: helpers |
| 0x00028380-0x00029050 | Path utilities (current directory and its stack) |
| 0x00029050-0x00029fb0 | FileCopy (the cache's copy and inflate thread) |
| 0x0002d260-0x0002d380 | Zip glue (packed header, uncompress) |

Evidence: the decompiled functions and their assembly where the
pseudocode was unclear (`Path::MakeAbsolute`'s formatted outputs), the
format notes `docs/formats/mgf.md` and `docs/formats/xdvdfs.md`, and the
retail disc: `test_vfs` `Retail.*` mounts the folder and the image, and
checks every header CRC, block CRC and content CRC of all 53 archives.

Parity tests: `tests/vfs/test_parity_files.cpp` (each test names the
function whose rule it checks); format tests `test_mgf.cpp`,
`test_xdvdfs.cpp`; source tests `test_gamesource.cpp`; retail
`test_retail.cpp`.

## Manifest

| File | Class | Notes |
| --- | --- | --- |
| `src/vfs/Path.h`, `Path.cpp` | P | path rules |
| `src/vfs/FileManager.h`, `FileManager.cpp` | M | FileManager (P), drives (O: what XAPI and the kernel served) |
| `src/vfs/StreamIO.h`, `StreamIO.cpp` | M | StreamIO (P), host-drive writes (O) |
| `src/vfs/FileCache.h`, `FileCache.cpp` | P | the cache's API in its disabled form |
| `src/vfs/PackedMgf.h`, `PackedMgf.cpp` | F | packed `.mgf` |
| `src/vfs/MgfArchive.h`, `MgfArchive.cpp` | F | plain `.mgf` |
| `src/vfs/XdvdfsImage.h`, `XdvdfsImage.cpp` | F | the disc image (the Xbox kernel's, no game code) |
| `src/vfs/XbeIdentity.h`, `XbeIdentity.cpp` | F | the XBE certificate, read as data |
| `src/vfs/FileSystem.h`, `Vfs.*`, `DirectoryFs.*`, `PrefixFs.h`, `Glob.*` | O | OpenMA's file system stack (from OpenMM2) |
| `src/vfs/GameSource.h`, `GameSource.cpp` | O | game data source detection and checks |
| `tools/matool/cmd_{source,ls,cat,extract}.cpp` | O | tools |

## Functions

### Path (`src/vfs/Path.*`)

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `path::fixSlashes` | `0x000283b0 Path::FixSlashes` | verified | every `/` becomes `\` |
| `path::hasDrive` | the drive tests in `0x00028720`, `0x00025f00`, `0x00024920` | verified | an ASCII letter then `:`; `File::Exists` uses the C runtime's `isalpha`, the same in the "C" locale |
| `path::split` | `0x000285f0 Path::Split` with the C runtime's `_splitpath` (`0x001d0d68`) and `_makepath` (`0x001d0f26`) | verified | drive is any character followed by `:`; folders up to the last separator; the extension from the last `.` when it lies in the name; each part cut to 255 characters; a `\` appended to a non-empty folder part. The runtime's `_splitpath` is its multibyte build, but its lead-byte table (`0x0052a541`) marks no byte, so every byte stands alone. An empty path fails, as the original returns false |
| `path::parentDir` | `0x000283e0 Path::GetParentDir` | verified | `\` for an empty directory; drops one trailing `\`, then cuts after the previous `\`; the parent of `\` is the empty string |
| `path::makeAbsolute` | `0x00028720 Path::MakeAbsolute` | verified | rooted (`\`) or drive-letter folder parts are kept; a leading `..\` is resolved once against the parent of the current directory (with no current directory the `..` is dropped); a leading `.\` is dropped once; otherwise the current directory is prefixed, and with none the folders are dropped and the name rooted. Nothing else is resolved (`a\..\b` hashes as written). OpenMA: an empty path gives the current directory (the original reads an uninitialised folder buffer there) |
| `CurrentDirectory::get` | `0x00028380 Path::GetCurrentDir` | verified | the global at `0x0033d9a8`, `\` at start |
| `CurrentDirectory::set` | `0x00028460 Path::SetCurrentDir` | verified | rooted or drive paths replace it; `..\x` replaces the last folder; `.\x` (with a current directory) and relative paths are appended; a trailing `\` is ensured. OpenMA: an empty result gets its `\` (the original tests the byte before its buffer) |
| `CurrentDirectory::push` | `0x00028f70 Path::PushDir` | verified | saves the directory, then sets the argument when it is not empty |
| `CurrentDirectory::pop` | `0x00028e00 Path::PopDir` | verified | restores the last saved one through `SetCurrentDir`; false when none |
| `CurrentDirectory` (the object) | the global `0x0033d9a8` and the deque at `0x00366eec` | deviation | one per `FileManager` instead of a process global, so tools and tests can hold several; the game holds one |

### FileManager (`src/vfs/FileManager.*`)

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `FileManager::FileManager` | `0x00021040 FileManager::FileManager`, `0x000267a0 FileManager::Create` | verified | packages enabled (+5); the current directory captured as the root (+6); `Create` then pushes `\` (`0x002e863c`) |
| `FileManager::addPackage` | `0x00020f10 FileManager::AddPackage`, `0x00020970 FileManager::LoadMgfDirectory` | deviation | opened raw (StreamIO flags `0x11`: read, no MakeAbsolute, no package lookup); the header's magic, version and `fileTableBytes == fileCount * 28` checked in that order; every entry in table order: a new hash is added, a known one replaced only when the stored `mtime` is strictly older (unsigned compare); `sharedCount` summed; the package listed. Deviation: a packed `.mgf` is mounted as the archive it holds (the original mounts the inflated copy the cache made, see FileCache). Not modelled: the original needs `InitPools` to have made its file pool first |
| `FileManager::unmountAll` | `0x000205e0 FileManager::RemoveAllPackages`, `0x00020380 FileManager::ClearFiles` | deviation | OpenMA: forgets every package and file for the relaunch between levels. The original never unmounts: every level ends with a reboot through `XLaunchNewImage` (called from `0x00081810` and others); `RemoveAllPackages` runs only in the destructor |
| `FileManager::findFile` | `0x00020190 FileManager::FindFile` | verified | `Crc32::HashStrNoCase` of the path as given (callers pass MakeAbsolute's result), then the hash map |
| `FileManager::findFileByHash` | `0x0001fa00 FileManager::FindFileByHash` | verified | the first record with the hash; collisions are not detected |
| `FileManager::packagesEnabled` | `0x0001f680 FileManager::ArePackagesEnabled` | verified | |
| `FileManager::setPackagesEnabled` | `0x0001f900 FileManager::SetPackagesEnabled` | verified | off: push the root directory, then clear the flag; on: pop, then set it |
| `FileManager::exists` | `0x00024920 File::Exists` | verified | empty: false; MakeAbsolute; packages on and no drive letter: the hash lookup; otherwise the drive (FindFirstFile, so folders exist too). Inferred: a path without a drive with the packages off names no drive file (the original handed it to XAPI) |
| `FileManager::getTime` | `0x00024320 File::GetTime`, `0x0001f650 FileTimeToUnixTime` | deviation | packages on: the record's `mtime`, 0 when not found (drive paths included); off: the drive file's last write time in Unix seconds, in UTC where the original converted to the console's local time |
| `FileManager::sharedCount` | FileManager+0x114 | verified | the sum of the packages' `sharedCount` (a statistic) |
| `FileManager::openRecord` | the member branch of `0x00025f00` | openma | a window of the package's bytes |
| `FileManager::setKeepPaths` | `0x000204a0 FileManager::InitPools(true, ...)` | openma | for tools: read each package's tree and keep the records' paths, like the directory-tree mode retail never enables. Off by default |
| `mapDrive`, `mapHostDrive`, `unmapDrive`, `openDriveFile`, `statDriveFile`, `hostPathForWrite` | XAPI and the kernel (D:, U:, T:, Z:) | openma | the drive table: D: is the game source; host drives are folders, names matched without regard to case, `..` refused |

### StreamIO (`src/vfs/StreamIO.*`)

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `StreamIO::open` | `0x00025f00 StreamIO::Open` | deviation | already open: `0x80070005`; empty path: `0x80070002`; the flags are ORed into the state word as they are read (read; write, with `0x04` also create-always; `0x08`, `0x40`, `0x20`), and a failed open leaves them there (`Close` clears the word only for an open stream), so the next open carries them: the state, not that call's flags, decides the package lookup, the empty-file refusal and the buffer, while the drive open (read, write, create-always) follows the call's flags (fixed in review: OpenMA rebuilt the state at every open); neither read nor write in the state: `0x80070002`; MakeAbsolute unless `0x10` (then slashes only); the packages are searched when they are on, the open is not raw, the state has no write bit and the path has no drive letter, and a miss fails with `0x80070004` (no fallback); a member is named `<package>::<path>`; buffer rule: whole file under 4 KiB or with `0x08` above 4 KiB (the flag added), else 4 KiB, none with `0x40`; an empty disc file opened read-only fails with `0x8007000D`; on the first open of a member whose record has no content CRC it is computed unless `0x100`. Deviation: the position starts at 0; the original's Open never sets it (only the constructor zeroes it, and `Close` keeps it), so a stream reopened after `Close` would start where the last file was left, and on an OS file at the last member's base offset too. Not ported: the content cache (`0x80`, an optimisation) and loose OS-file records (never made on retail). OpenMA: writes go to host drives only |
| `StreamIO::read` | `0x00024d90 StreamIO::Read` | verified | not open `0x80070003`, nothing asked `0x80070002`, not readable `0x8007000B`, past the end `0x80070008` and nothing read |
| `StreamIO::write` | `0x00025100 StreamIO::Write` | deviation | not open `0x80070003`, nothing given `0x80070002`, not writable `0x8007000C`. Deviation: OpenMA's size after a write is the end of the file. The original's buffered write raises its size only to the fill of its 4 KiB buffer (not to the position written) and to the OS file's size at each `0x00024b90 StreamIO::Flush`, so `GetSize` lags behind until the buffer is flushed or the stream closed; its unbuffered write never changes the size. The buffered write's dirty bit (`0x20000000`, cleared by `Flush`) is not kept in the state, so it never shows in `flags()` |
| `StreamIO::seek` | `0x000254a0 StreamIO::Seek` | deviation | Begin refuses a negative offset (`0x80070007`); Current and End (`size - offset`) wrap in 32 bits; past the end refused (`0x80070006`) for a read-only buffered stream and any readable unbuffered one. Deviation: the unbuffered original passes the absolute target to `SetFilePointer` with the caller's origin, so its OS position goes astray for Current and End; OpenMA reads from the recorded position. OpenMA: a closed stream refuses with `0x80070003` (the original does not check) |
| `StreamIO::tell` | `0x000244c0 StreamIO::Tell` | verified | |
| `StreamIO::size` | `0x00024a20 StreamIO::GetSize` | verified | 0 and `0x80070003` when closed |
| `StreamIO::isEof` | `0x00024470 StreamIO::IsEOF` | verified | |
| `StreamIO::close` | `0x000253b0 StreamIO::Close` | verified | state back to constructed; false when not open. The reference count is not kept (`AddRef` and `OpenShared` are not ported) |
| `StreamIO::flags` | `0x000245b0 StreamIO::GetFlags` | verified | the whole state word |
| `contentCrc` (StreamIO.cpp) | `0x00025820 StreamIO::ComputeCrc` | verified | the engine CRC of the whole content from the seed, read 4 KiB at a time |

### FileCache (`src/vfs/FileCache.*`)

The original copies each packed archive to the Xbox's cache drive while a
movie or the loading screen plays, inflating it (`FileCopy`,
`0x00029050-0x00029fb0`), and mounts the copy. OpenMA mounts the packed
archives in place, so its FileCache is the original's own cache-disabled
case (enabled byte at +0 clear), which answers before looking at the path.
The API stays so the intro and the loading screen port one-to-one.

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `FileCache::request` | `0x00021bc0 FileCache::Request` | verified | disabled branch: true |
| `FileCache::isCached` | `0x000217b0 FileCache::IsCached` | verified | disabled branch: true |
| `FileCache::getProgress` | `0x00021800 FileCache::GetProgress` | verified | disabled branch: 100 |
| `FileCache::getCachedPath` | `0x00021720 FileCache::GetCachedPath` | verified | disabled branch: the path itself |

### Formats (`src/vfs/PackedMgf.*`, `MgfArchive.*`, `XdvdfsImage.*`, `XbeIdentity.*`)

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `PackedMgf::open` | `0x0002d2c0 Zip::ParsePackedHeader` | verified | the magic at +4, then the CRC over the header's last 0x1C bytes and the table, compared with the first dword. OpenMA also refuses what the original would misread: `tableBytes != blockCount * 12`, a table beyond the first 128 KiB, a block size of 0 or above 128 KiB, a block count that does not cover `unpackedSize`, a block past the end of the file |
| `PackedMgf::blockOffset` | `0x00029190 FileCopy::DecompressAndWrite` | verified | the first block's table offset, then each next block where the previous one ends (the other offsets are never read) |
| `PackedMgf::decodeBlock` | `0x00029190 FileCopy::DecompressAndWrite`, `0x0002d290 Zip::Uncompress` | deviation | the packed bytes' CRC first, then zlib inflate into a `blockSize` buffer. Deviation: the inflated size must be `blockSize` (the remainder for the last block), as reading by block index needs; the original appends whatever a block inflates to |
| `PackedMgf::readAt` | `0x00029b50 FileCopy::OnReadComplete` (the cache copy) | deviation | OpenMA reads the inflated archive in place, inflating blocks on demand and keeping eight |
| `PackedMgf::verify` | none | openma | every block, the table's offsets against the stream, `maxPackedBlock`, the zero padding |
| `MgfArchive::load` | `0x00020970 FileManager::LoadMgfDirectory` (reading) | verified | header and its three checks in order, then the file table from its offset; without the tree every entry's node is cleared. OpenMA: each table must lie inside the archive and is read 1 MiB at a time, so the sizes a damaged packed archive claims cost no memory beyond the bytes that can be read |
| `MgfArchive::loadTree` | `0x00020970` (tree branch), `0x0001f8a0 MgfArchive::NodeIndexToPtr`, `0x0001f8d0 MgfArchive::FileIndexToPtr` | verified | `nodeTableBytes == nodeCount * 24` checked, nodes and strings read. OpenMA: indices are checked (the original converts them unchecked) |
| `MgfArchive::nodePath` | `0x0001f7f0 FileManager::BuildNodePath` | verified | names from the root down, `\` after every name but the root's and the last |
| `MgfArchive::findByHash`, `open`, `stat`, `forEachFile`, `verify` | none | openma | per-archive lookups for tools; the game's lookup is `FileManager`'s |
| `XdvdfsImage` (all) | none (the Xbox kernel's file system) | inferred | from the retail image: every file compared with the disc's files; see `docs/formats/xdvdfs.md` |
| `readXbeIdentity`, `formatTitleId` | none (the XBE header, read as data) | inferred | title id, name, version and disk number from the certificate; nothing else is read |

## Missing

| MA | What | Porting needs |
| --- | --- | --- |
| `0x00024590 FileManager::SetContentCacheEnabled`, `0x00024c90 StreamIO::OpenFromContentCache`, `0x00025b10 ContentCache::Find`, `0x00025d30`, `0x00025e20`, `0x00026640 File::GetCrc`, `0x00026570 File::ComputeCrc` | the content cache keyed by content CRC (StreamIO flag `0x80`), on only during `0x000cccd0 Game::InitLevel` | an optimisation; port `File::GetCrc` when its callers (scene and Granny loaders) are ported. While the cache is on, a read-only open with `0x80` that misses it also gains `0x08` (the whole file buffered, to be added to the cache), which then shows in `flags()` |
| `0x00024630 StreamIO::OpenBuffer`, `0x00024780 StreamIO::OpenShared`, `0x000243f0 StreamIO::AddRef` | memory streams, shared opens, the reference count | their callers |
| `0x00024fb0`, `0x00025020`, `0x00025090` (typed array reads), `0x00025390 WriteWide`, `0x00025750 WriteString`, `0x000259e0 Printf` | StreamIO helpers | their callers |
| `0x00024a90 FillBuffer`, `0x00024b90 Flush`, `0x000244e0 GrowBuffer` | the read/write buffer | nothing: OpenMA reads through `RandomAccessFile`; results do not depend on it |
| `0x000242f0`, `0x00024300` | the open-log hook (`-loadorder`) | a development aid, not needed |
| `0x0001f6a0`-`0x0001f9a0`, `0x0001fa50`, `0x0001fe50`, `0x0001fea0`, `0x00020690 MakeDirPath` | the directory-tree mode | not needed: retail never enables it (`InitPools(false, ...)` at `0x000c7710`) |
| `0x00021160`-`0x00021d00` (enabled paths), `0x00029050`-`0x00029fb0` | the Z: cache, `Control.cache`, the FileCopy thread | replaced: packed archives are read in place |
| `0x000c7710 World::MountCoreArchives`, `0x00011f40`, `0x000140e0`, `0x00012df0` | which packages are mounted when | the boot and level-loading port (game module); `vfs::bootPackagePaths` lists the boot order |
| `0x0001f4f0` | the command-line switches (`clearcache`, `fillcache`, `loadorder`, `m:`) | the boot port |

## Summary

Path 10 rows: verified 9, deviation 1. FileManager 13 rows: verified 7,
deviation 3, openma 3. StreamIO 10 rows: verified 7, deviation 3. FileCache
4 rows: verified 4. Formats 11 rows: verified 5, deviation 2, openma 2,
inferred 2. In all 48 rows: verified 32, deviation 9, inferred 2, openma 5.
