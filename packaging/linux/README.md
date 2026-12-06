# DataReel Desktop (DRDesk) Linux RPMs

Linux releases ship as RPMs only: `drdesk-<version>-1.el8.x86_64.rpm`,
`-1.el9` and `-1.el10`, with the DataReel Secure Browser in
`/opt/drdesk/sbrowser`, owned by root, as its README asks. The sample
applications are not shipped.

```sh
DATAREEL_DIR=../datareel packaging/linux/make_linux_rpms.sh     # el8, el9 and el10
packaging/linux/make_linux_rpms.sh 9                            # one release
SKIP_BUILD=1 packaging/linux/make_linux_rpms.sh                 # RPMs from the staged builds
```

Each RHEL release is built in a Rocky Linux container (podman, no root)
with `container_build.sh`: it builds wxWidgets 3.3.4 once as static
libraries with the webview library (kept in `~/3plibs/drdesk_rhel_builds`),
then the Secure Browser (DataReel as `libdatareel.so` next to it), and runs
`sbpolicy_test`. RHEL 8 uses GCC Toolset 13. `container_rpm.sh` then makes
the RPM from `rpm/drdesk.spec` in a container of the same release (nothing
is compiled there) and checks that the Secure Browser files in the RPM
match its `sbrowser.manifest`. `container_test_rpm.sh` installs each RPM
with the EPDB RPM in a clean container and checks it: `rpm -V`, the
manifest, the libraries, `sbpolicy_test`, and the guard starting the
browser as a normal user (`NO_TEST=1` skips the tests).

The RPMs go to `release/` with a `.sha256sum` each, next to the Encrypted
Password Database RPMs from `EPDB_RPMS` (each checked against its
`.sha256sum`). The Secure Browser runs `epdb_auth_tool`, `fcrypt` and
`fdecrypt` only from `/usr/bin`, so the DRDesk RPM requires them; EPDB
bundles fcrypt. Install both with dnf:

```sh
sudo dnf install drdesk-2.0.0-1.el9.x86_64.rpm encrypted-password-database-2026.108-1.el9.x86_64.rpm
```

On RHEL 8 in FIPS mode use `encrypted-password-database-fips-*.el8`. On
RHEL 10, WebKitGTK 4.1 comes from EPEL (`sudo dnf install epel-release`).

The RPM installs:

| Path | What |
| --- | --- |
| `/opt/drdesk/sbrowser` | The Secure Browser, exactly as built, with its manifest |
| `/opt/drdesk/docs` | README, CHANGELOG, LICENSE, the Secure Browser README and security design |
| `/usr/share/applications/drdesk-sbrowser.desktop` | The menu entry (GNOME: Internet) |
| `/usr/share/icons/hicolor/*/apps/drdesk*` | The icons |
