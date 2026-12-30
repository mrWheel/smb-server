<!--
smb-server - change log of the smb-server repository
Copyright (C) 2026 Willem Aandewiel (mrWheel)
This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <https://www.gnu.org/licenses/>.
-->

# Changelog

fileVersion: [7] - 07-12-2026 - 23:10

## [0.4.0] - 30-12-2026

- Opening a directory without saying it is one no longer fails (`cp -R`).
- Files and folders can be renamed and moved (`FileRenameInformation`), also
  from a hidden temporary file to a normal name.
- A directory listing that does not fit in one answer no longer drops the
  entry at the boundary.
- New `discard_hidden_files` setting (default off): names with a leading dot
  are accepted from the client and never written to the filesystem. They live
  in RAM (PSRAM first; 16 entries of at most 64 KiB, oldest dropped first) so
  that they behave like files: macOS reopens, lists and renames them. Existing ones
  on the filesystem can still be read and deleted.

## [0.3.2] - 07-12-2026

- `smb_server`: fixed the `Failed to allocate client buffers` connection
  drop — the two initial 8 KB client buffers used plain `malloc()`, which
  only allocates within internal RAM, and on a busy device no contiguous
  8 KB internal block is guaranteed next to Wi-Fi, lwIP and the web
  stacks, so SMB clients were dropped right after connecting. The buffers
  now come from PSRAM first with an internal fallback (the same strategy
  as the grown request buffers); sockets copy through lwIP pbufs, so
  PSRAM buffers are safe.

## [0.3.1] - 27-11-2026

- `smb_server`: fixed the `Failed to grow request buffer` disconnect that
  survived the grow-on-demand fix — growth used plain `realloc()`, which
  only allocates within internal RAM, and no contiguous 64 KB internal
  block survives next to Wi-Fi, lwIP and the app tasks, so large uploads
  were still disconnected in a retry loop. Grown request buffers now
  migrate to PSRAM via `heap_caps_realloc()` (internal fallback); grow
  failures log the largest free internal block and free PSRAM bytes.
- `smb_server`: fixed a forced disconnect during file uploads — the
  receive loop now grows the per-connection request buffer to the
  announced NetBIOS frame size (clients send up to the advertised
  64 KB `max_write_size` WRITE requests in one frame) instead of
  disconnecting with `NetBIOS frame exceeds buffer size`.
- `smb_server`: always-grant `SMB2_LOCK` (0x0a) with a success response
  instead of `STATUS_NOT_SUPPORTED`.
- `smb_server`: fixed `cp` exiting 1 with `fcopyfile failed: RPC struct is
  bad` on macOS — the FLUSH and LOCK responses now carry the 4-byte body
  MS-SMB2 2.2.9/2.2.30 require (header-only bodies make the macOS kernel
  decoder return EBADRPC; only `cp` fsyncs, so `cat`/`dd` never hit it).
- `smb_server`: corrected `STATUS_NOT_SUPPORTED` to `0xC0000272`
  (MS-ERREF 2.3.1); `0xC00000BB` is not a documented status and macOS
  treats it like a malformed response.
- `smb_server`: `FILE_ALL_INFORMATION` now follows MS-FSCC 2.4.2
  (NetworkOpen + Standard + FileName) instead of a Basic-first layout
  that made macOS read EndOfFile 0.
- `smb_server`: FileEa/Position/Allocation/AttributeTag/Stream info
  classes and a minimal self-relative security descriptor are answered
  spec-correctly instead of `STATUS_NOT_SUPPORTED`.
- `smb_server`: `TREE_DISCONNECT` releases only the handles of the
  disconnected tree (handles track their tree id); macOS keeps `IPC$` and
  the disk share on one connection and disconnected `IPC$` mid-copy.
- `smb_server`: added framing-desync diagnostics (hex dump of the
  offending frame on oversized/ill-typed NetBIOS frames and on stalled
  partial frames). The mid-WRITE-stream desync seen during earlier
  testing did not reproduce after the FLUSH/LOCK response-body and
  tree-scoped TREE_DISCONNECT fixes — the acceptance copies complete
  with zero framing warnings.
- Example app: the verbosity tweak is a `__attribute__((constructor))`
  that silences `smb_protocol`/`smb_packet` before `app_main()` (bare
  `esp_log_level_set` calls at file scope do not compile).
- Example app: octal 80 MHz PSRAM enabled with
  `CONFIG_SPIRAM_IGNORE_NOTFOUND` (large WRITE frames grow the request
  buffer into PSRAM; bootable without PSRAM), and the LittleFS partition
  enlarged to 1.125 MB (OTA slots trimmed, table fits 4 MB flash) so
  ~150 KB test uploads fit.

## 0.3.0

- Restored a buildable application at the repository root (root
  `CMakeLists.txt`, `main/` and symlinked example configuration) so
  `idf.py build`/`flash` from the checkout builds the basic example, the same
  layout as the ringFileStore repository; the example inside the component
  remains the single source.
- Added the standard GPL-3.0 copyright/license header to every `.c`, `.h`
  and `.md` file (Copyright (C) 2026 Willem Aandewiel (mrWheel)).
- Removed the development-tool directory from the example tree.
- Component manifest version set to 0.3.0.

## 0.2.0

- Custom in-house SMB2/SMB3 server implementation in `components/smb_server`
  (an early `libsmb2_port` vendoring experiment was abandoned before release
  and removed; the component never shipped with libsmb2).
- Removed `tools/vendor_libsmb2.sh`, `tools/check_registry_ready.sh`, the
  unused root project build entry point and the root-only partition table /
  `flash_data/` folder.
- Reorganized the repository for ESP Component Registry publication: the
  example moved to `components/smb_server/examples/basic` and became
  self-contained (own manifest, partition table and LittleFS assets).
- Kept WiFi provisioning, mDNS and filesystem mounting in the example,
  outside the reusable `smb_server` component.

## 0.1.0

- Initial project scaffold.
