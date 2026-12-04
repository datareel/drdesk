#!/usr/bin/env python3
"""Writes the HTML documentation set in docs/html from the Markdown files
of this repository, in the DataReel documentation style.

usage: python3 docs/bin/make_html_docs.py      (run from any folder)

Needs python3-markdown (dnf install python3-markdown, apt install
python3-markdown, or pip install markdown). Edit the Markdown files and
run the script again; do not edit the .html pages. The style sheet, the
script and the logos in docs/html/css, js and images are copies of the
DataReel 7 documentation's (datareel/docs/css/datareel.css and so on).

The pages are listed in PAGES below. A link in the Markdown to another
listed file goes to its page; a link to any other file of the repository
goes to that file (../../path), so the set also works from a source tree.
The DataReel web site makes its own pages from the same Markdown and
the same PAGES list (tools/dr2_site/make_drdesk_pages.py in the websites
repository), so keep PAGES in step with that script.
"""
import html
import os
import re
import sys

import markdown

TOP = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
OUT = os.path.join(TOP, 'docs', 'html')
TITLE = 'DataReel Desktop'

# (source file, page, menu label, page title, description)
PAGES = [
    ('README.md', 'index.html', 'Overview', 'DataReel Desktop (DRDesk)',
     'The DataReel Desktop framework library (drdeskfw), sample applications and the new '
     'application template, for Windows and Linux.'),
    ('docs/building.md', 'building.html', 'Building', 'Building DataReel Desktop (DRDesk)',
     'Build the framework and the applications with CMake on Linux and Windows: wxWidgets, DataReel, '
     'options and troubleshooting.'),
    ('docs/drdeskfw.md', 'drdeskfw.html', 'Developer guide', 'drdeskfw developer guide',
     'The drdeskfw classes, the application lifecycle and its hooks, grids and printing, threads, '
     'server shutdown and a walkthrough for a new application.'),
    ('docs/applications.md', 'applications.html', 'Applications', 'Sample applications',
     'drskel, drsplit, echoserv, httpspy, mdigrid, the newapp template and the DataReel Secure Browser.'),
    ('templates/newapp/README.md', 'newapp.html', 'New app', 'New application template',
     'Start a new application from templates/newapp: the steps, where code goes and MDI applications.'),
    ('sbrowser/README.md', 'sbrowser.html', 'Secure Browser', 'DataReel Secure Browser',
     'The locked-down browser for banking and brokerage sites: building, installing, files, site '
     'settings and the password database.'),
    ('sbrowser/docs/security.md', 'sbrowser_security.html', 'Browser security', 'DataReel Secure Browser security design',
     'The Secure Browser design, threat model, architecture, CVE check and its limits.'),
    ('sbrowser/docs/claude-code.md', 'sbrowser_claude_code.html', 'Claude Code site',
     'Claude Code in the Secure Browser',
     'The Claude Code default site: its hosts and settings, the Recent menu, default sites and the '
     'security tradeoffs against a bank site.'),
    ('CHANGELOG.md', 'changelog.html', 'Changelog', 'Changelog',
     'What changed in each release and phase of DataReel Desktop.'),
]
LICENSE_PAGE = ('LICENSE', 'license.html', 'License', 'License',
                'GNU Lesser General Public License version 3 or later.')

# Linked from their parent page instead of the header, which has room for seven
NOT_IN_NAV = ('sbrowser_security.html', 'sbrowser_claude_code.html')

HEAD = '''<!doctype html>
<!-- Generated from {src} by docs/bin/make_html_docs.py; edit that file, not this page -->
<!-- Copyright (c) 2001-2026 DataReel Software Development -->
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="description" content="{desc}">
<title>{title}</title>
<link rel="stylesheet" href="css/datareel.css">
<link rel="icon" href="images/favicon.ico" sizes="any">
<link rel="icon" type="image/png" sizes="192x192" href="images/datareel_icon_192.png">
<link rel="apple-touch-icon" href="images/datareel_icon_apple_touch.png">
<script src="js/datareel.js"></script>
</head>
<body class="dr-doc">
<header class="dr-header">
  <a class="dr-brand" href="index.html"><img class="dr-logo-light" src="images/datareel_logo.svg" alt="DataReel" width="173" height="48"><img class="dr-logo-dark" src="images/datareel_logo_dark.svg" alt="DataReel" width="173" height="48"><span>DataReel Desktop</span></a>
  <nav class="dr-nav" aria-label="Documentation sections">{nav}</nav>
</header>
<main class="dr-main">
'''

FOOT = '''</main>
<footer class="dr-footer">DataReel Desktop (DRDesk) {version} &middot; Copyright (c) 2001-2026 DataReel Software Development &middot; <a href="license.html">LGPL 3 or later</a><br>wxWidgets is a trademark of its owners. DataReel Desktop is based on wxWidgets and is not affiliated with or endorsed by the wxWidgets project.</footer>
</body>
</html>
'''


def version():
    # The CMake project version: project(drdesk VERSION 2.0.0 ...)
    text = open(os.path.join(TOP, 'CMakeLists.txt'), encoding='utf-8').read()
    m = re.search(r'project\s*\([^)]*VERSION\s+([0-9.]+)', text)
    return m.group(1) if m else ''


def slugify(value, separator):
    # GitHub style anchors, so the links inside the Markdown keep working
    value = value.strip().lower()
    value = re.sub(r'[^\w\s-]', '', value)
    return re.sub(r'\s', separator, value)


def link_target(src, url):
    """Where a link in the Markdown file src goes from docs/html."""
    if re.match(r'[a-z]+:', url) or url.startswith('#'):
        return url
    path, _, frag = url.partition('#')
    full = os.path.normpath(os.path.join(os.path.dirname(src), path)).replace(os.sep, '/')
    pages = {p[0]: p[1] for p in PAGES + [LICENSE_PAGE]}
    if full in pages:
        path = pages[full]
    elif os.path.exists(os.path.join(TOP, full)):
        path = '../../' + full
    else:
        sys.exit('make_html_docs.py: %s links to %s, which does not exist' % (src, url))
    return path + ('#' + frag if frag else '')


def fix_links(src, md):
    def repl(m):
        return '](' + link_target(src, m.group(1)) + ')'
    return re.sub(r'\]\(([^)\s]+)\)', repl, md)


def fix_lists(md):
    """GitHub accepts 2 space nested lists, 3 space continuations and
    fenced code inside list items; Python-Markdown wants 4 spaces and
    indented code. Re-indent the lines under a list item, and turn a
    fenced block inside a list item into an indented code block."""
    out, in_list, code_indent, fence = [], False, None, False
    for line in md.split('\n'):
        stripped = line.lstrip(' ')
        indent = len(line) - len(stripped)
        if fence:                               # inside a fenced block at the margin
            fence = not stripped.startswith('```')
            out.append(line)
            continue
        if code_indent is not None:             # inside a fenced block in a list item
            if stripped.startswith('```'):
                code_indent = None
                out.append('')
            else:
                out.append(' ' * 8 + line[min(indent, code_indent):] if line.strip() else '')
            continue
        if stripped.startswith('```'):
            if in_list and indent > 0:
                code_indent = indent
                out.append('')
                continue
            # a fence at the margin: copy it through to its end
            out.append(line)
            in_list, fence = False, True
            continue
        if re.match(r'(\d+\.|[-*]) ', line):
            in_list = True
        elif line.strip() and indent == 0:
            in_list = False
        elif in_list and line.strip() and indent < 4:
            line = '    ' + stripped
        out.append(line)
    return '\n'.join(out)


def nav(current):
    links = []
    for p in PAGES:
        if p[1] in NOT_IN_NAV:
            continue
        cur = ' aria-current="page"' if p[1] == current else ''
        links.append('<a href="%s"%s>%s</a>' % (p[1], cur, html.escape(p[2])))
    return ''.join(links)


def write(page, src, title, desc, body):
    text = HEAD.format(src=src, desc=html.escape(desc), title=html.escape(title) + ' | DataReel',
                       nav=nav(page)) + body + FOOT.format(version=version())
    with open(os.path.join(OUT, page), 'w', encoding='utf-8', newline='\n') as f:
        f.write(text)


def convert(src, page, label, title, desc):
    md = open(os.path.join(TOP, src), encoding='utf-8').read()
    md = re.sub(r'\A# [^\n]*\n', '', md)        # the page heading is the title
    md = fix_links(src, fix_lists(md))
    body = markdown.markdown(md, extensions=['tables', 'fenced_code', 'toc', 'sane_lists'],
                             extension_configs={'toc': {'slugify': slugify}})
    body = body.replace('<table>', '<table class="dr-table">')
    # The README opens with its own summary; the other pages get the description as a lead
    lead = '' if src == 'README.md' else '<p class="dr-lead">%s</p>\n' % html.escape(desc)
    write(page, src, title, desc, '<h1>%s</h1>\n%s%s\n' % (html.escape(title), lead, body))


def license_page():
    src, page, label, title, desc = LICENSE_PAGE
    text = open(os.path.join(TOP, src), encoding='utf-8').read()
    write(page, src, title, desc,
          '<h1>License</h1>\n<p>DataReel Desktop (DRDesk) is free software under the GNU Lesser General Public '
          'License version 3 or later, the same license as DataReel 7. The full text:</p>\n'
          '<pre>%s</pre>\n' % html.escape(text))


def main():
    os.makedirs(OUT, exist_ok=True)
    for p in PAGES:
        convert(*p)
    license_page()
    print('make_html_docs.py: wrote %d pages in %s' % (len(PAGES) + 1, OUT))


if __name__ == '__main__':
    main()
