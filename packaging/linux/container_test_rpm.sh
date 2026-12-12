#!/bin/bash
# Installs drdesk-<version>-1.el<N>.x86_64.rpm with the Encrypted Password
# Database RPM in a clean Rocky Linux <N> container and checks it.
#   $1 = RHEL major version. Mount: /rpms (the release folder, read only)
# Run by make_linux_rpms.sh (NO_TEST=1 skips it), or by hand:
#   podman run --rm -v release:/rpms:z,ro quay.io/rockylinux/rockylinux:9 \
#     bash /src/packaging/linux/container_test_rpm.sh 9
V=$1
fail() { echo "rhel$V test: FAILED: $*"; exit 1; }
REPOS="--enablerepo=crb"; [ "$V" = 8 ] && REPOS="--enablerepo=powertools"
# A current system, as users have: the images can be older than the repositories
dnf -y -q upgrade > /tmp/dnf.log 2>&1 || { tail -20 /tmp/dnf.log; fail "dnf upgrade"; }
dnf -y -q $REPOS install epel-release >> /tmp/dnf.log 2>&1 || { tail -20 /tmp/dnf.log; fail "epel-release"; }
D=$(ls /rpms/drdesk-[0-9]*.el$V.x86_64.rpm | head -1)
E=$(ls /rpms/encrypted-password-database-[0-9]*.el$V.x86_64.rpm | head -1)
[ -n "$D" ] && [ -n "$E" ] || fail "no RPMs for el$V in /rpms"
(cd /rpms && sha256sum -c --quiet $(basename $D).sha256sum $(basename $E).sha256sum) || fail "sha256"
dnf -y -q $REPOS install $D $E >> /tmp/dnf.log 2>&1 || { tail -30 /tmp/dnf.log; fail "dnf install"; }
echo "rhel$V test: installed $(rpm -q drdesk) and $(rpm -q encrypted-password-database)"

rpm -V drdesk && echo "rhel$V test: rpm -V drdesk clean" || fail "rpm -V drdesk"
[ "$(stat -c %U:%a /opt/drdesk/sbrowser)" = "root:755" ] || fail "/opt/drdesk/sbrowser is $(stat -c %U:%a /opt/drdesk/sbrowser)"
cd /opt/drdesk/sbrowser || fail "no /opt/drdesk/sbrowser"
grep -v '^#' sbrowser.manifest | sha256sum -c --quiet - || fail "files do not match sbrowser.manifest"
echo "rhel$V test: /opt/drdesk/sbrowser matches sbrowser.manifest ($(grep -vc '^#' sbrowser.manifest) files)"
missing=$(ldd sbrowser-app sbrowser libsbpolicy.so 2>/dev/null | grep 'not found')
[ -z "$missing" ] || fail "missing libraries: $missing"
echo "rhel$V test: all libraries found"
mkdir -p /tmp/sbtest
./sbpolicy_test /tmp/sbtest > /tmp/sbtest.log 2>&1 || { tail -20 /tmp/sbtest.log; fail "policy tests failed"; }
tail -1 /tmp/sbtest.log
for t in epdb_auth_tool fcrypt fdecrypt; do [ -x /usr/bin/$t ] || fail "/usr/bin/$t missing"; done
echo "rhel$V test: /usr/bin/epdb_auth_tool, fcrypt and fdecrypt installed"

# The guard as a normal user with no display: it must check every file
# and start sbrowser-app, which then stops because there is no display
useradd -m sbtest
out=$(su - sbtest -c "env -u LD_LIBRARY_PATH -u DISPLAY -u WAYLAND_DISPLAY /opt/drdesk/sbrowser/sbrowser" 2>&1 | head -5)
echo "$out" | sed "s/^/rhel$V test: sbrowser said: /"
echo "$out" | grep -qiE 'manifest|changed after|owned by|cannot start sbrowser-app' && fail "the guard refused to start the browser"
echo "$out" | grep -qiE 'symbol lookup error|error while loading shared libraries' && fail "sbrowser-app could not load its libraries"
echo "$out" | grep -qi 'Unable to initialize GTK' || fail "sbrowser-app did not reach GTK start-up"
echo "rhel$V test: the guard checked the files and started sbrowser-app"
command -v desktop-file-validate >/dev/null && desktop-file-validate /usr/share/applications/drdesk-sbrowser.desktop
grep -q '^Categories=Network;WebBrowser;' /usr/share/applications/drdesk-sbrowser.desktop && echo "rhel$V test: menu entry under Internet"
echo "rhel$V test: PASSED"
