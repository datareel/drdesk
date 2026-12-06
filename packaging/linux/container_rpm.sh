#!/bin/bash
# Builds drdesk-<version>-1.el<N>.x86_64.rpm inside a Rocky Linux <N>
# container from the rhel<N> folder of the staged Linux package.
#   $1 = RHEL major version. Mounts: /src (ro), /stage (the package folder), /rpms (output)
V=$1
dnf -y -q install rpm-build cpio > /tmp/dnf.log 2>&1 || { tail -20 /tmp/dnf.log; exit 1; }
rpmbuild -bb --define "_topdir /tmp/rpmbuild" --define "dist .el$V" \
  --define "_drdesk_stage /stage/rhel$V" --define "_drdesk_common /stage/common" \
  /src/packaging/linux/rpm/drdesk.spec > /tmp/rpmbuild.log 2>&1 || { tail -30 /tmp/rpmbuild.log; exit 1; }
cp /tmp/rpmbuild/RPMS/x86_64/drdesk-*.el$V.x86_64.rpm /rpms/ || exit 1
f=$(ls /rpms/drdesk-*.el$V.x86_64.rpm)
# The Secure Browser files in the RPM must match its manifest
rm -rf /tmp/x && mkdir /tmp/x && cd /tmp/x && rpm2cpio $f | cpio -idm --quiet
cd /tmp/x/opt/drdesk/sbrowser && grep -v '^#' sbrowser.manifest | sha256sum -c --quiet - \
  && echo "rhel$V: $(basename $f): Secure Browser files match sbrowser.manifest" \
  || { echo "rhel$V: $(basename $f): files do NOT match sbrowser.manifest"; exit 1; }
rpm -qp --requires $f | grep -v '^rpmlib' | tr '\n' ' ' | sed "s/^/rhel$V: requires: /"; echo
