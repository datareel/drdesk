#!/bin/bash
# ------------------------------------------------------------------ #
# DataReel Desktop (DRDesk) Linux binaries: one RHEL build.
# Runs inside a Rocky Linux container started by make_linux_rpms.sh.
#   $1 = RHEL major version (8, 9 or 10)
# Mounts:
#   /src      DRDesk source tree (read only)
#   /datareel DataReel 7 source tree (read only)
#   /wxsrc    wxWidgets 3.3.4 source tree (read only)
#   /work     build folders and the static wxWidgets build (kept between runs)
#   /out      the rhel<N> folder of the package is written here
# wxWidgets is built once per RHEL release as static libraries with the
# webview library, so the programs need only the system GTK 3, WebKitGTK,
# OpenSSL, p11-kit, libfido2 and libpsl libraries.
# ------------------------------------------------------------------ #
set -o pipefail
V=$1
case "$V" in 8|9|10) ;; *) echo "usage: $0 8|9|10"; exit 1 ;; esac
JOBS=$(nproc)
WX=/work/wx-3.3.4-rhel$V
LOG=/work/logs-rhel$V
mkdir -p $LOG

# ---- build tools and development libraries ----
REPOS=""
case "$V" in
  8)  REPOS="--enablerepo=powertools"; WEBKIT=webkit2gtk3-devel ;;
  9)  REPOS="--enablerepo=crb";        WEBKIT=webkit2gtk3-devel ;;
  10) REPOS="--enablerepo=crb";        WEBKIT=webkit2gtk4.1-devel ;;
esac
PKGS="gcc-c++ make cmake pkgconf-pkg-config bzip2 file findutils which gtk3-devel $WEBKIT
 libSM-devel libXtst-devel libXxf86vm-devel libxkbcommon-devel libcurl-devel libsecret-devel
 openssl-devel zlib-devel libstdc++-static"
# libstdc++-static: the guard (sbrowser) links the C++ library statically
# Optional: smart card sign-in (p11-kit) and security keys (libfido2, libpsl).
# The Secure Browser builds without them, with those features off.
OPTIONAL="p11-kit-devel libfido2-devel libpsl-devel"
# RHEL 8's GCC 8 is old for C++17 code: use GCC Toolset 13. Its newer
# library parts are linked into the programs, so they run on any RHEL 8.
[ "$V" = 8 ] && PKGS="$PKGS gcc-toolset-13-gcc-c++"
echo "rhel$V: installing build packages"
# The container images can be older than the repositories: update first
dnf -y -q upgrade > $LOG/dnf-upgrade.log 2>&1 || { tail -20 $LOG/dnf-upgrade.log; exit 1; }
# EPEL: WebKitGTK 4.1 on RHEL 10 and some development packages on 8 and 9
dnf -y -q $REPOS install epel-release > $LOG/dnf-epel.log 2>&1 || { tail -20 $LOG/dnf-epel.log; exit 1; }
dnf -y -q $REPOS install $PKGS > $LOG/dnf.log 2>&1 || { tail -30 $LOG/dnf.log; exit 1; }
for p in $OPTIONAL; do
  dnf -y -q $REPOS install $p >> $LOG/dnf.log 2>&1 || echo "rhel$V: $p is not available: that feature is off"
done
[ "$V" = 8 ] && source /opt/rh/gcc-toolset-13/enable
echo "rhel$V: $(gcc --version | head -1), $(cmake --version | head -1)"

# ---- static wxWidgets 3.3.4 with webview ----
if [ ! -x $WX/bin/wx-config ] || [ ! -f $WX/lib/libwx_gtk3u_webview-3.3.a ]; then
  echo "rhel$V: building wxWidgets 3.3.4 (static, webview)"
  rm -rf /work/wxbuild-rhel$V && mkdir -p /work/wxbuild-rhel$V && cd /work/wxbuild-rhel$V || exit 1
  /wxsrc/configure --prefix=$WX --disable-shared --with-gtk=3 --enable-webview \
    --disable-mediactrl --without-opengl --without-libnotify --without-sdl \
    --with-libpng=builtin --with-libjpeg=builtin --with-libtiff=builtin \
    --with-regex=builtin --with-expat=builtin --with-zlib=builtin \
    CFLAGS="-fPIC -O2" CXXFLAGS="-fPIC -O2" > $LOG/wx-configure.log 2>&1 || { tail -30 $LOG/wx-configure.log; exit 1; }
  make -j$JOBS > $LOG/wx-make.log 2>&1 || { tail -30 $LOG/wx-make.log; exit 1; }
  make install > $LOG/wx-install.log 2>&1 || { tail -30 $LOG/wx-install.log; exit 1; }
fi
[ -f $WX/lib/libwx_gtk3u_webview-3.3.a ] || { echo "rhel$V: wxWidgets has no webview library"; exit 1; }
echo "rhel$V: wxWidgets $($WX/bin/wx-config --version) static"

COMMON="-DDATAREEL_DIR=/datareel -DwxWidgets_CONFIG_EXECUTABLE=$WX/bin/wx-config -DCMAKE_BUILD_TYPE=Release"
OUT=/out/rhel$V
rm -rf $OUT && mkdir -p $OUT

# ---- the Secure Browser: DataReel as a shared library next to it ----
B=/work/build-sbrowser-rhel$V
rm -rf $B
echo "rhel$V: building the DataReel Secure Browser"
cmake -S /src -B $B $COMMON -DDRDESK_SHARED_DATAREEL=ON -DDRDESK_BUILD_SBROWSER=ON > $LOG/sb-cmake.log 2>&1 \
  || { tail -30 $LOG/sb-cmake.log; exit 1; }
grep -E 'sbrowser:' $LOG/sb-cmake.log
cmake --build $B -j$JOBS > $LOG/sb-build.log 2>&1 || { grep -E 'error|Error' $LOG/sb-build.log | head -20; exit 1; }
# The policy tests (a writable work folder; the shipped default sites are
# found next to the program). The test's own exit status decides.
mkdir -p /tmp/sbtest-rhel$V
$B/sbrowser/bin/sbpolicy_test /tmp/sbtest-rhel$V > $LOG/sb-test.log 2>&1; rc=$?
tail -1 $LOG/sb-test.log
[ $rc -eq 0 ] || { grep -i fail $LOG/sb-test.log | head -20; exit 1; }
cmake --install $B/sbrowser --prefix $OUT > $LOG/sb-install.log 2>&1 || { tail -20 $LOG/sb-install.log; exit 1; }
cp -p $B/sbrowser/bin/sbpolicy_test $OUT/sbrowser/

# ---- report ----
W=$(grep -c 'warning:' $LOG/sb-build.log)
echo "rhel$V: compiler warnings: $W"
echo "rhel$V: glibc needed: $(objdump -T $OUT/sbrowser/sbrowser-app $OUT/sbrowser/sbrowser 2>/dev/null | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -1)"
missing=$(ldd $OUT/sbrowser/sbrowser-app $OUT/sbrowser/sbrowser 2>/dev/null | grep 'not found')
[ -n "$missing" ] && { echo "rhel$V: missing libraries:"; echo "$missing"; exit 1; }
ls $OUT/sbrowser
echo "rhel$V: done"
