<!--
 fileVersion: [2] 27-11-2026 - 20:20

 PUBLISHING.md - how to publish a component to the ESP Component Registry.
 Copyright (C) 2026 Willem Aandewiel (mrWheel)
 SPDX-License-Identifier: GPL-3.0-or-later
-->

# Publish smb_server to the ESP Component Registry

The repository and local ESP-IDF app are named `smb_server`. The registry
component is named `smb_server`. The component directory holds its
manifest, CMake registration, public headers, C sources and registry README.
The root app is for local development in VS Code.

## Prepare the first release

- Complete the implementation and run the tests in the project prompt.
- Choose a license you can grant for the source, put its text in
  `components/smb_server/LICENSE` and set the matching SPDX identifier in
  `idf_component.yml` (`GPL-3.0-or-later`).
- Set the first release version in the manifest, update the README with actual
  usage and tested support, and add the repository URL when it exists.
- Use the namespace assigned to your publishing account.
- To ship a standalone example through the Registry, add it under
  `components/smb_server/examples/` with its own project CMake file and
  a main-component manifest referencing the actual published component.
  Keep the root example for local development.

## Package locally

Open an ESP-IDF terminal in the repository root, then run:

```sh
cd components/smb_server
compote component pack --name smb_server
```

Inspect the generated archive in `dist/` and build a separate ESP-IDF app
to verify the public dependency and include files before releasing.

## Upload and install

After signing in to the Registry and configuring a publishing profile,
run this from the same component directory:

```sh
compote component upload --name smb_server --namespace mrWheel
```

To install the released component from another ESP-IDF project, run:

```sh
idf.py add-dependency "mrWheel/smb_server^0.3.0"
```

Use the actual namespace and release version. Keep Registry credentials
outside the project and its archives.

## Post-release smoke test (before announcing the release)

Verify the **packed archive**, not just the checkout. The example inside the
archive resolves the component through `override_path`, whose build name is
the folder name — so unpack the archive into a throwaway project as
`components/smb_server` (folder MUST be named `smb_server`):

```sh
mkdir -p /tmp/smb_smoke/components/smb_server
tar -xzf components/smb_server/dist/smb_server_<version>.tgz \
  -C /tmp/smb_smoke/components/smb_server
idf.py -C /tmp/smb_smoke/components/smb_server/examples/basic set-target esp32s3
idf.py -C /tmp/smb_smoke/components/smb_server/examples/basic flash
```

The board needs PSRAM enabled for large WRITE frames (the example's
`sdkconfig.defaults` sets octal 80 MHz PSRAM with
`CONFIG_SPIRAM_IGNORE_NOTFOUND`); the boot log must show the PSRAM chip
(`octal_psram: vendor id`). Then mount the share from macOS and run the
acceptance matrix:

```sh
mount_smbfs //guest@<device-ip>/ESP32 /tmp/smbtest
cp 150k.bin /tmp/smbtest/cp.bin;   echo $?   # must be 0
cmp 150k.bin /tmp/smbtest/cp.bin            # must be identical
cat 150k.bin > /tmp/smbtest/cat.bin; echo $? # must be 0 (regression guard)
cmp 150k.bin /tmp/smbtest/cat.bin
rm /tmp/smbtest/cp.bin /tmp/smbtest/cat.bin
```

The serial log during the uploads must contain no
`Failed to grow request buffer` line (that is the PSRAM request-buffer
growth working). Consumers pinning the component (e.g. lastDSMRlogger's
`main/idf_component.yml`) replace any `override_path` block with the plain
registry pin (`mrwheel/smb_server: ^<version>`) once the smoke test passes.

[Espressif publishing documentation](https://docs.espressif.com/projects/idf-component-manager/en/latest/publish/how_to_upload_component.html)