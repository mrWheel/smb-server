<!--
smb-server - SMB protocol specification notes used while implementing the handlers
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

# SMB2 and srvsvc Protocol References

fileVersion: [2] - 27-11-2026 - 19:54

This file records the authoritative references used for the custom SMB2 server implementation.

## Microsoft Open Specifications

### MS-SRVS: Server Service Remote Protocol

- Overview: https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-srvs/
- Current published specification: revision 39.0, 2024-09-16
- PDF: https://winprotocoldocs-bhdugrdyduf5h2e4.b02.azurefd.net/MS-SRVS/%5bMS-SRVS%5d.pdf
- DOCX: https://winprotocoldocs-bhdugrdyduf5h2e4.b02.azurefd.net/MS-SRVS/%5bMS-SRVS%5d-240916.docx

Use MS-SRVS for:

- NetrShareEnum operation and opnum mapping
- SHARE_ENUM_STRUCT and SHARE_INFO containers
- SHARE_INFO_1 fields: name, share type, and comment
- srvsvc named-pipe behavior and result status
- NDR pointer and string requirements for srvsvc data

### MS-RPCE: Remote Procedure Call Protocol Extensions

- Overview: https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rpce/
- Current published specification: revision 35.0, 2024-09-16
- PDF: https://winprotocoldocs-bhdugrdyduf5h2e4.b02.azurefd.net/MS-RPCE/%5bMS-RPCE%5d.pdf
- DOCX: https://winprotocoldocs-bhdugrdyduf5h2e4.b02.azurefd.net/MS-RPCE/%5bMS-RPCE%5d-240916.docx

Use MS-RPCE for:

- DCE/RPC request and response PDU headers
- BIND and BIND_ACK packet fields
- NDR32 transfer syntax and data representation
- Fragment length, call ID, allocation hint, context ID, and PDU flags
- Presentation context and transfer syntax validation

## Samba Interoperability References

Samba contains a mature interoperable srvsvc implementation and generated NDR bindings. It is useful as an implementation reference, not as a library dependency for this project.

- Samba repository: https://github.com/samba-team/samba
- srvsvc server implementation: https://github.com/samba-team/samba/tree/master/source4/rpc_server/srvsvc/dcesrv_srvsvc.c
- Samba3 srvsvc implementation: https://github.com/samba-team/samba/tree/master/source3/rpc_server/srvsvc/srv_srvsvc_nt.c
- Samba srvsvc client tests: https://github.com/samba-team/samba/tree/master/source4/torture/rpc/srvsvc.c
- Samba NetAPI share mapping: https://github.com/samba-team/samba/tree/master/source3/lib/netapi/share.c
- Samba srvsvc client share listing: https://github.com/samba-team/samba/tree/master/source3/rpcclient/cmd_srvsvc.c
- Samba IDL build list: https://github.com/samba-team/samba/blob/master/librpc/idl/wscript_build

Relevant Samba symbols:

- `srvsvc_NetShareEnum`
- `srvsvc_NetShareInfoCtr`
- `srvsvc_NetShareCtr1`
- `srvsvc_NetShareInfo1`
- `ndr_table_srvsvc`
- `NDR_SRVSVC_NETSHAREENUM`

## Hardware-observed wire facts

These facts are captured from macOS `smbutil` against this ESP32 server:

- macOS begins with SMB1 multi-protocol negotiate: signature `ff 53 4d 42`.
- The SMB1 request offers `NT LM 0.12` and `SMB 2.002`.
- The server bridges only this negotiate preamble and then uses SMB2 signature `fe 53 4d 42`.
- macOS sends raw NTLMSSP type 1, receives a raw type 2 challenge, and sends raw type 3.
- SMB2 Session Setup completes with guest flag `IS_GUEST`.
- macOS connects to `IPC$`, creates `srvsvc`, and sends `FSCTL_PIPE_TRANSCEIVE` (`0x0011c017`).
- The first RPC PDU is DCE/RPC BIND (`ptype 0x0b`).
- The server returns a 56-byte NDR32 BIND_ACK and macOS proceeds to an RPC REQUEST.
- The observed NetrShareEnum request has `ptype 0x00` and `opnum 0x000f`.
- The current hand-written NDR response is sent, but macOS still rejects it and eventually reports `Broken pipe` after ECHO retries.
- Samba's `librpc/idl/srvsvc.idl` is the concrete IDL reference for the current encoder: `srvsvc_NetShareInfoCtr` level 1, `srvsvc_NetShareCtr1`, `srvsvc_NetShareInfo1`, and `srvsvc_NetShareEnum` function 0x24.

Additional facts captured from macOS `cp`/`cat`/`dd` against this ESP32
server during the 0.3.1 debugging on hardware (ESP32-S3, macOS
`mount_smbfs` guest mount):

- `cp` copies byte-exact data but exited 1 with `fcopyfile failed: RPC
  struct is bad`. That string is errno 73 `EBADRPC`, returned by the macOS
  kernel SMB2 client when a response body fails its structure decode.
  Root cause: the FLUSH (MS-SMB2 2.2.9) and LOCK (MS-SMB2 2.2.30)
  responses were sent header-only; both MUST carry a 4-byte body
  (`StructureSize = 4` + `Reserved = 0`). `cat >`/`dd` never send FLUSH,
  which is why only `cp` (which fsyncs before close) hit the bug.
- A response carrying an undocumented NTSTATUS is also mapped by the macOS
  client to this generic decode failure: `STATUS_NOT_SUPPORTED` must be
  `0xC0000272` (MS-ERREF 2.3.1); the previously used `0xC00000BB` is not a
  documented status and behaves like a malformed response.
- `FILE_ALL_INFORMATION` (MS-FSCC 2.4.2) is
  `FileNetworkOpenInformation (56) + FileStandardInformation (24) +
  FileNameInformation (u32 length + UTF-16LE name)`; a
  Basic-first layout makes the macOS client read `FileAttributes` as
  `AllocationSize` and `EndOfFile = 0`.
- The macOS kernel client keeps `IPC$` and the disk tree on one TCP
  connection and disconnects `IPC$` mid-copy, so `TREE_DISCONNECT` must
  release only handles opened on that tree (handles track `tree_id`);
  connection-wide cleanup silently closes the in-flight copy's file
  handles and the copy then completes against missing handles.
- `cp` probes `FileFsAttributeInformation` (QUERY_INFO info_type 0x02,
  info_class 5) after every completion; the current `STATUS_NOT_SUPPORTED`
  answer is tolerated by macOS and is not part of the failure path.

## Current implementation rule

Do not make further NetrShareEnum byte-layout changes from memory alone. Derive the response from MS-SRVS and the generated Samba srvsvc NDR model, then validate the exact DCE/RPC response bytes on hardware.

The next response must contain:

- A valid DCE/RPC RESPONSE PDU
- The observed request call ID
- Correct NDR32 data representation and fragment length
- Correct `SHARE_ENUM_STRUCT` level/union layout
- One `SHARE_INFO_1` entry for the configured share
- Correct deferred UTF-16LE strings, including null termination
- `totalentries`, resume handle semantics, and final `WERROR` status in the specified order
