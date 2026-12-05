#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Print (or write) the Q2C-LCARS release version for the checked-out commit.

Every merge to main publishes ``v1.3.<N>``, N being the number of commits in
main's history, so each release is newer than the last and newer than the
``1.2.0-beta.1`` the fork inherited from HelixScreen. The in-app updater
compares these numbers, so a shallow clone (which would count one commit) is
refused rather than producing a version that goes backwards.

    python3 scripts/lcars_release_version.py               # prints 1.3.57
    python3 scripts/lcars_release_version.py --write VERSION.txt
"""
import argparse
import subprocess
import sys

RELEASE_LINE = "1.3"


def release_version(commit_count: int) -> str:
    if commit_count < 1:
        raise ValueError(f"commit count must be at least 1, got {commit_count}")
    return f"{RELEASE_LINE}.{commit_count}"


def git_output(*args: str) -> str:
    return subprocess.run(["git", *args], check=True, capture_output=True,
                          text=True).stdout.strip()


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--write", metavar="PATH", help="also write the version to PATH")
    args = parser.parse_args(argv)

    if git_output("rev-parse", "--is-shallow-repository") == "true":
        print("error: shallow clone: the commit count would be wrong. "
              "Check out with fetch-depth: 0.", file=sys.stderr)
        return 1

    version = release_version(int(git_output("rev-list", "--count", "HEAD")))
    if args.write:
        with open(args.write, "w", encoding="utf-8") as out:
            out.write(version + "\n")
    print(version)
    return 0


if __name__ == "__main__":
    sys.exit(main())
