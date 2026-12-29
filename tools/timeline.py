"""Rewrites the list of every commit in docs/TIMELINE.md from git. The issues above it are written by hand.

    python tools/timeline.py

Run it after committing: a commit can't list itself, so the newest one shows up the next time."""
import pathlib
import re
import subprocess
from datetime import date

ROOT = pathlib.Path(__file__).resolve().parent.parent
REPO = "https://github.com/ngentil/LoRat/commit/"
MARK = "<!-- every commit: written by tools/timeline.py -->\n"


def issues_by_commit():
    """Which issues each commit is linked from in the challenges log."""
    found, issue = {}, None
    for line in (ROOT / "docs/CHALLENGES.md").read_text(encoding="utf-8").splitlines():
        if line.startswith("#"):
            head = re.match(r"### (\d+)\. ", line)
            issue = int(head[1]) if head else None
        if issue:
            for commit in re.findall(r"/commit/([0-9a-f]{7})", line):
                found.setdefault(commit, set()).add(issue)
    return found


def commits():
    log = subprocess.run(["git", "log", "--reverse", "--date=short-local", "--format=%h%x09%ad%x09%s", "--abbrev=7"],
                         cwd=ROOT, capture_output=True, text=True, encoding="utf-8", check=True).stdout
    return [line.split("\t", 2) for line in log.splitlines()]


def main():
    page = ROOT / "docs/TIMELINE.md"
    links, rows, out, day = issues_by_commit(), commits(), [], None
    for commit, when, subject in rows:
        if when != day:
            day = when
            d = date.fromisoformat(day)
            out.append(f"\n### {d.day} {d:%B %Y}\n\n")
        subject = subject.replace("<", "&lt;").replace("|", "\\|")
        about = ", ".join(f"[#{n}](#issue-{n})" for n in sorted(links.get(commit, ())))
        out.append(f"- [`{commit}`]({REPO}{commit}) {subject}" + (f" ({about})" if about else "") + "\n")
    top = page.read_text(encoding="utf-8").split(MARK)[0]
    page.write_text(top + MARK + f"\n{len(rows)} so far, oldest first.\n" + "".join(out), encoding="utf-8")


if __name__ == "__main__":
    main()
