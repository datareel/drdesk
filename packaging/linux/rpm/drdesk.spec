# DataReel Desktop (DRDesk) binary RPM, one per RHEL release.
# Built by packaging/linux/container_rpm.sh from the rhel<N> folder of the
# staged builds of make_linux_rpms.sh (nothing is compiled here):
#   rpmbuild -bb --define "_drdesk_stage <rhel<N> folder>" --define "_drdesk_common <common folder>" drdesk.spec
# The DataReel Secure Browser goes to /opt/drdesk/sbrowser, owned by root, as
# its README asks. The sample applications are not shipped.

%global debug_package %{nil}
%global __strip /bin/true
# The Secure Browser checks its files against sbrowser.manifest: rpmbuild
# must not change them (no strip, no build-id links, no rpath edits)
%global __brp_strip %{nil}
%global __brp_strip_static_archive %{nil}
%global __brp_strip_comment_note %{nil}
%global __brp_check_rpaths %{nil}
%global _build_id_links none
# libdatareel and libsbpolicy are private to /opt/drdesk/sbrowser
%global __provides_exclude_from ^/opt/.*$
%global __requires_exclude ^(libdatareel\\.so|libsbpolicy\\.so).*$

Name:           drdesk
Version:        2.1.0
Release:        0.1%{?dist}
Summary:        DataReel Desktop (DRDesk): the DataReel Secure Browser
License:        LGPL-3.0-or-later
URL:            https://datareel.com/info_drdesk.php
ExclusiveArch:  x86_64
# epdb_auth_tool, fcrypt and fdecrypt in /usr/bin for the Secure Browser's
# password database and encrypted profiles (EPDB bundles fcrypt)
Requires:       /usr/bin/epdb_auth_tool
Requires:       /usr/bin/fcrypt
Requires:       /usr/bin/fdecrypt
# Dictionaries for sites with spell_check (the Claude Code site)
Recommends:     hunspell-en-US

%description
DataReel Desktop (DRDesk) is a GUI application framework for Windows and
Linux, based on wxWidgets and the DataReel C/C++ API. This package has
the DataReel Secure Browser, built on DRDesk: a locked-down browser for
banking, brokerage and other web apps, in /opt/drdesk/sbrowser.

%install
mkdir -p %{buildroot}/opt/drdesk %{buildroot}%{_datadir}/applications
cp -a %{_drdesk_stage}/sbrowser %{buildroot}/opt/drdesk/sbrowser
cp -a %{_drdesk_common}/../docs %{buildroot}/opt/drdesk/docs
sed 's,^Exec=.*,Exec=env -u LD_LIBRARY_PATH /opt/drdesk/sbrowser/sbrowser,' \
  %{_drdesk_common}/drdesk-sbrowser.desktop > %{buildroot}%{_datadir}/applications/drdesk-sbrowser.desktop
mkdir -p %{buildroot}%{_datadir}/icons/hicolor/scalable/apps
cp %{_drdesk_common}/icons/sbrowser.svg %{buildroot}%{_datadir}/icons/hicolor/scalable/apps/drdesk-sbrowser.svg
cp %{_drdesk_common}/icons/scalable.svg %{buildroot}%{_datadir}/icons/hicolor/scalable/apps/drdesk.svg
for f in %{_drdesk_common}/icons/*x*.png; do
  n=$(basename $f .png)
  mkdir -p %{buildroot}%{_datadir}/icons/hicolor/$n/apps
  cp $f %{buildroot}%{_datadir}/icons/hicolor/$n/apps/drdesk.png
done
chmod -R go-w %{buildroot}/opt

%files
%defattr(-,root,root,-)
/opt/drdesk
%{_datadir}/applications/drdesk-sbrowser.desktop
%{_datadir}/icons/hicolor/*/apps/drdesk*

%changelog
* Fri Dec 11 2026 DataReel Software Development <https://datareel.com> - 2.1.0-0.1
- Development of 2.1.0 (bug fixes and feature updates after 2.0.0)

* Sat Dec 12 2026 DataReel Software Development <https://datareel.com> - 2.0.0-5
- The AI-assisted guide (AGENTS.md and the task guides in docs/ai) is
  installed in /opt/drdesk/docs; the programs are unchanged

* Fri Dec 11 2026 DataReel Software Development <https://datareel.com> - 2.0.0-4
- Spell checking per site (spell_check), on for the Claude Code site:
  checked on this computer with hunspell, suggestions in the right-click
  menu, no word list is written

* Sun Dec 06 2026 DataReel Software Development <https://datareel.com> - 2.0.0-3
- Built with DataReel 7.5.2
- The Claude Code site allows the frames artifacts and connector views
  load from (*.claudeusercontent.com, *.claudemcpcontent.com)
- Import libraries are no longer installed
- The taskbar shows the Secure Browser's icon (the windows now match
  drdesk-sbrowser.desktop)

* Sun Dec 06 2026 DataReel Software Development <https://datareel.com> - 2.0.0-2
- The Secure Browser with the Claude Code default site and the Recent menu
- Pop-ups no longer close a site on WebKitGTK 2.54 (RHEL 10); sign-in
  pop-ups open in a window of their own
- Right-click editing menu, Find in Page (Ctrl+F), sign-in fill inside
  web components (Chase)
- Default sites the user has not changed follow newer releases

* Fri Dec 04 2026 DataReel Software Development <https://datareel.com> - 2.0.0-1
- DataReel Desktop 2.0.0: the DataReel Secure Browser 1.4 in /opt/drdesk/sbrowser
