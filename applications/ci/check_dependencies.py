"""Report upstream revisions without changing any source files or lockfiles."""
import os
import pathlib
import subprocess
import sys
import tomllib

ROOT = pathlib.Path(__file__).resolve().parents[2]
LOCK = ROOT / "applications/crossfolio-todo/Cargo.lock"


def git(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT, text=True).strip()


def revisions():
    for package in tomllib.loads(LOCK.read_text())["package"]:
        source = package.get("source", "")
        if source.startswith("git+"):
            url, spec = source[4:].split("?branch=")
            branch, pinned = spec.split("#")
            yield package["name"], url, branch, pinned
    yield ("CrossPoint", "https://github.com/crosspoint-reader/crosspoint-reader",
           "develop", git("merge-base", "HEAD", "upstream/develop"))


def main():
    report = ["### CrossFolio dependency review", "",
              "| Component | Locked | Upstream | Review |", "|---|---|---|---|"]
    updates = False
    for name, url, branch, pinned in revisions():
        head = git("ls-remote", "--exit-code", url, f"refs/heads/{branch}").split()[0]
        link = "Current"
        if head != pinned:
            updates = True
            link = f"[Changes]({url}/compare/{pinned}...{head})"
        report.append(f"| {name} | {pinned[:9]} | {head[:9]} | {link} |")
    text = "\n".join(report)
    print(text)
    if "GITHUB_STEP_SUMMARY" in os.environ:
        with open(os.environ["GITHUB_STEP_SUMMARY"], "a") as output:
            print(text, file=output)
    if updates:
        print("A newer revision needs review. No pins were changed.", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
