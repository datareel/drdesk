#!/bin/bash
# ------------------------------------------------------------------ #
# DataReel Desktop (DRDesk) Linux RPMs: the DataReel Secure Browser in
# /opt/drdesk/sbrowser, drdesk-<version>-1.el8/el9/el10.x86_64.rpm.
# Builds the Secure Browser for RHEL 8, 9 and 10 in Rocky Linux containers
# (podman), makes one RPM per release in the same containers, and puts
# them in OUTDIR with the Encrypted Password Database RPMs (EPDB bundles
# fcrypt), each with its .sha256sum. Install with
#   sudo dnf install drdesk-<version>-1.el<N>.x86_64.rpm encrypted-password-database-<v>-1.el<N>.x86_64.rpm
#
#   packaging/linux/make_linux_rpms.sh [8] [9] [10]
#
# Environment (defaults in brackets):
#   DATAREEL_DIR  DataReel 7 source tree            [../datareel]
#   WX_SRC        wxWidgets 3.3.4 source tree       [~/3plibs/build/wxWidgets-3.3.4]
#   WORK          build folders, static wxWidgets   [~/3plibs/drdesk_rhel_builds]
#   OUTDIR        where the RPMs are written        [./release]
#   EPDB_RPMS     folder with the Encrypted Password Database RPMs for
#                 el8, el8 FIPS, el9 and el10 and their .sha256sum files
#                 (EPDB bundles fcrypt): shipped next to the DRDesk RPMs, which
#                 require /usr/bin/epdb_auth_tool, fcrypt and fdecrypt
#                 [~/distrib/encrypted_password_database_2026_108]
# ------------------------------------------------------------------ #
set -o pipefail
SRC=$(cd "$(dirname "$0")/../.." && pwd)
DATAREEL_DIR=$(cd "${DATAREEL_DIR:-$SRC/../datareel}" 2>/dev/null && pwd) || { echo "DATAREEL_DIR not found"; exit 1; }
WX_SRC=$(cd "${WX_SRC:-$HOME/3plibs/build/wxWidgets-3.3.4}" 2>/dev/null && pwd) || { echo "WX_SRC not found"; exit 1; }
WORK=${WORK:-$HOME/3plibs/drdesk_rhel_builds}
OUTDIR=${OUTDIR:-$SRC/release}
EPDB_RPMS=${EPDB_RPMS:-$HOME/distrib/encrypted_password_database_2026_108}
ls "$EPDB_RPMS"/encrypted-password-database-*.el{8,9,10}.x86_64.rpm >/dev/null 2>&1 \
  || { echo "EPDB_RPMS: no el8, el9 and el10 Encrypted Password Database RPMs in $EPDB_RPMS"; exit 1; }
VERSION=$(sed -n 's/^ *VERSION \([0-9.]*\).*/\1/p' "$SRC/CMakeLists.txt" | head -1)
VERSIONS=${*:-8 9 10}
NAME=drdesk-${VERSION}-rhel
STAGE=$WORK/stage/$NAME
mkdir -p "$WORK" "$OUTDIR" "$STAGE"
command -v podman >/dev/null || { echo "podman is needed"; exit 1; }
echo "DRDesk ${VERSION}: rhel builds ${VERSIONS}"

# ---- one container per RHEL release, in parallel (SKIP_BUILD=1: RPMs only) ----
# Run a copy of the build script, so editing it cannot change a running build
cp "$SRC/packaging/linux/container_build.sh" "$WORK/container_build.sh"
pids=""
[ -n "$SKIP_BUILD" ] && VBUILD="" || VBUILD="$VERSIONS"
for v in $VBUILD; do
  podman run --rm --storage-opt overlay.ignore_chown_errors=true \
    -v "$SRC":/src:z,ro -v "$DATAREEL_DIR":/datareel:z,ro -v "$WX_SRC":/wxsrc:z,ro \
    -v "$WORK":/work:z -v "$STAGE":/out:z \
    quay.io/rockylinux/rockylinux:$v bash /work/container_build.sh $v \
    > "$WORK/rhel$v.log" 2>&1 &
  pids="$pids $!:$v"
done
fail=0
for p in $pids; do
  wait ${p%%:*} || { echo "rhel${p##*:}: FAILED, see $WORK/rhel${p##*:}.log"; fail=1; }
  cat "$WORK/rhel${p##*:}.log" | grep -E '^rhel[0-9]+:|sbpolicy'
done
[ $fail = 0 ] || exit 1

# ---- only the DataReel Secure Browser is shipped (/opt/drdesk/sbrowser) ----
for v in $VERSIONS; do
  R="$STAGE/rhel$v"
  for d in "$R"/*; do
    [ "$(basename "$d")" = sbrowser ] || rm -rf "$d"
  done
done

# ---- files the RPMs take from the source ----
mkdir -p "$STAGE/common/icons" "$STAGE/docs"
cp "$SRC/packaging/linux/"*.desktop "$STAGE/common/"
for s in 16 24 32 48 64 128 256 512; do
  f="$SRC/images/icons/datareel_icon_$s.png"
  [ -f "$f" ] && cp "$f" "$STAGE/common/icons/${s}x${s}.png"
done
cp "$SRC/images/icons/datareel_icon.svg" "$STAGE/common/icons/scalable.svg"
cp "$SRC/icons/browser_icon.svg" "$STAGE/common/icons/sbrowser.svg"
cp "$SRC/LICENSE" "$SRC/README.md" "$SRC/CHANGELOG.md" "$STAGE/docs/"
cp "$SRC/sbrowser/README.md" "$STAGE/docs/sbrowser_README.md"
cp "$SRC/sbrowser/docs/security.md" "$STAGE/docs/sbrowser_security.md"
cp "$SRC/AGENTS.md" "$STAGE/docs/" && mkdir -p "$STAGE/docs/ai" && cp "$SRC/docs/ai/"*.md "$STAGE/docs/ai/"

# ---- the DRDesk RPMs: /opt/drdesk/sbrowser, one per RHEL release ----
for v in $VERSIONS; do
  podman run --rm --storage-opt overlay.ignore_chown_errors=true \
    -v "$SRC":/src:z,ro -v "$STAGE":/stage:z,ro -v "$OUTDIR":/rpms:z \
    quay.io/rockylinux/rockylinux:$v bash /src/packaging/linux/container_rpm.sh $v \
    > "$WORK/rpm-rhel$v.log" 2>&1 || { echo "rhel$v RPM: FAILED, see $WORK/rpm-rhel$v.log"; cat "$WORK/rpm-rhel$v.log"; exit 1; }
  grep '^rhel' "$WORK/rpm-rhel$v.log"
done
(cd "$OUTDIR" && for f in drdesk-${VERSION}-*.rpm; do sha256sum "$f" > "$f.sha256sum"; done)

# ---- the Encrypted Password Database and fcrypt RPMs, shipped with them ----
for f in "$EPDB_RPMS"/encrypted-password-database-*.el*.x86_64.rpm; do
  (cd "$EPDB_RPMS" && sha256sum -c --quiet "$(basename "$f").sha256sum") || { echo "sha256 check failed: $f"; exit 1; }
  cp "$f" "$f.sha256sum" "$OUTDIR/"
done

# ---- install each RPM with EPDB in a clean container and check it (NO_TEST=1 skips) ----
if [ -z "$NO_TEST" ]; then
  for v in $VERSIONS; do
    podman run --rm --storage-opt overlay.ignore_chown_errors=true \
      -v "$SRC":/src:z,ro -v "$OUTDIR":/rpms:z,ro \
      quay.io/rockylinux/rockylinux:$v bash /src/packaging/linux/container_test_rpm.sh $v \
      > "$WORK/test-rhel$v.log" 2>&1 || { cat "$WORK/test-rhel$v.log"; exit 1; }
    grep '^rhel' "$WORK/test-rhel$v.log"
  done
fi

echo "RPMs in $OUTDIR:"
(cd "$OUTDIR" && cat drdesk-${VERSION}-*.rpm.sha256sum encrypted-password-database-*.rpm.sha256sum)
