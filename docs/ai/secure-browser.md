# Administering the DataReel Secure Browser

The Secure Browser opens one site per window and process, only on that
site's hosts. The full guides are `sbrowser/README.md` (settings, files,
administration) and `sbrowser/docs/security.md` (design, threat model,
limits). Follow `AGENTS.md`: never weaken the browser to make a site
work (rule 3), back up before changing user data (rule 2), and never ask
for or read passwords, the password database, backups or profiles.

## Where things are

| File | Where |
| --- | --- |
| Program, `sbrowser.manifest`, `baseline.cfg`, `policy.cfg`, `default-sites/`, `help/` | `/opt/drdesk/sbrowser` (RPM) or `Program Files\DataReel\DataReel Desktop\sbrowser` |
| `settings.cfg`, `sites/<id>.site`, `profiles/`, `icons/`, `default-sites-added.txt` | `~/.sbrowser` or `%APPDATA%\sbrowser` |
| Password database `sbrowser.ehd`, `.ehx` and the audit log `sbrowser.log` | `~/.encrypted_password_database/docs` and the user folder |
| Open sites' engine data | `/dev/shm/sbrowser-<uid>/` (wiped when a site closes) |

## Adding a host a site needs

1. Open the site and reproduce the problem.
2. Read the audit log for `blocked <host>: not in this site's allowed
   hosts` at that time.
3. Decide with the person whether the host belongs to the site or a
   service it uses (sign-in, fraud check, captcha). Add that exact host,
   or `*.domain` for a service with many hosts, in Site Settings >
   Hosts: to Allowed hosts if it is a page, to Frame-only hosts if it
   only appears in a frame.
4. Close and reopen the site window; a site reads its settings when it
   starts.

Scripts, images and API calls to other hosts are not filtered (they are
not navigations), so they never need an entry.

## Site settings to know

| Field | Default | Note |
| --- | --- | --- |
| `allowed_hosts`, `frame_hosts` | | Comma separated; `*.bank.com` does not match `bank.com` |
| `cert_pins` | | Leaf certificate SHA-256; fails when the site renews its certificate |
| `storage` | `ephemeral` | `keep-site-data` keeps local storage (chart layouts), `keep-all` keeps the sign-in too; kept data is encrypted with fcrypt |
| `idle_minutes`, `keep_open`, `reload_minutes` | 10, 0, 0 | Idle sign-out, and the exceptions for trading pages |
| `allow_popups`, `allow_downloads`, ... | 0 | Turn on only what the site needs |
| `spell_check` | 0 | Local dictionaries, suggestions only, no word list |
| `user_agent` | | Empty uses Security > Settings; never fake another browser on a site with a bot check |
| `recent_pages`, `recent_paths` | 0 | The Recent menu, kept with the site's data |

## Administrator policy

Copy `policy.cfg.sample` to `policy.cfg` in the program folder (writable
only by administrators). Its values override every user's settings:

- `lock_sites = 1` and `sites_dir = <folder>` give every user the same
  read-only sites; default sites are not added then.
- `lock_settings`, `cve_check_at_start`, `cve_online`,
  `enforce_baseline`, `block_cvss` (9.0), `audit_log`, `ca_file` (a TLS
  inspection proxy's CA), `encrypt_site_data`, `vault_unlock_minutes`,
  `user_agent`.

Do not lower `block_cvss` or turn off `enforce_baseline` to open a site;
update the web engine instead.

## Default sites

`default-sites/*.site` (the Claude Code site in 2.0) is added to each
user's sites once, when the launcher first starts. A later release's
changed default replaces a user's copy only if the user has not changed
it; otherwise the user adds the new hosts by hand.

## Backups

Security > Back Up Everything writes one `.sbk` file encrypted with
fcrypt and a backup password the user chooses. Security > Restore from
Backup moves the replaced files to `before-restore-<date>-<time>`.
Backups restore between Linux and Windows; the engine's own cookies only
come back on the same system.
