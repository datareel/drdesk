# DR Desktop 2 guides for AI coding assistants

Short, task-oriented guides to DR Desktop (DataReel Desktop, DRDesk) 2:
building it, writing applications with the drdeskfw framework, running
and administering the DataReel Secure Browser, and troubleshooting.

AI-assisted use only: before you use any AI assistance, review your
agency's or company's AI usage policies and get formal written approval
from your management team, use only approved enterprise AI models, and
keep a person in the loop for every step. See "Before you use AI
assistance" in `AGENTS.md` and https://datareel.com/terms.php#ai-assisted.
Naming an AI tool is a reference only, not an endorsement.

Start with `AGENTS.md` in the top folder for the rules, setup, builds,
upgrades, forks and support, then:

- [Building and packaging](building.md): Linux and Windows builds, the
  build options, the RHEL RPMs and the Windows setup, the tests.
- [Writing applications](applications.md): a new application from
  `templates/newapp`, the drdeskfw hooks, threads and shutdown.
- [Secure Browser administration](secure-browser.md): site profiles,
  hosts, the administrator policy, default sites, backups and the
  password database.
- [Troubleshooting and support](troubleshooting-and-support.md):
  read-only checks, problems by area, when to stop, the support summary.

After changing `AGENTS.md` or a guide, run
`python3 docs/bin/make_ai_docs.py` to refresh `llms.txt` and
`llms-full.txt`.
