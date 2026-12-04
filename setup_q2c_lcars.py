#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Install or remove Q2C-LCARS from a Windows, Linux, or macOS computer.

Requires Python 3.8+ and an OpenSSH client. The printer must be reachable over
the local network and accept SSH. No password is stored by this script.
"""

import argparse
import ipaddress
import json
import re
import shlex
import shutil
import subprocess
import sys
import urllib.error
import urllib.request

REPOSITORY = "wardy-uk1/Q2C-LCARS"
API_URL = f"https://api.github.com/repos/{REPOSITORY}/releases?per_page=30"
USER_AGENT = "Q2C-LCARS-setup/1.0"
VERSION_RE = re.compile(
    r"^v?[0-9]+\.[0-9]+\.[0-9]+(?:-[0-9A-Za-z.-]+)?(?:\+[0-9A-Za-z.-]+)?$"
)
USERNAME_RE = re.compile(r"^[A-Za-z_][A-Za-z0-9._-]*$")
DNS_LABEL_RE = re.compile(r"^[A-Za-z0-9](?:[A-Za-z0-9-]{0,61}[A-Za-z0-9])?$")


class SetupError(Exception):
    """An error safe to show directly to the user."""


def valid_host(host):
    try:
        ipaddress.ip_address(host)
        return True
    except ValueError:
        if len(host) > 253:
            return False
        labels = host.rstrip(".").split(".")
        return bool(labels) and all(DNS_LABEL_RE.fullmatch(label) for label in labels)


def prompt_host():
    while True:
        host = input("Printer hostname or IP address: ").strip()
        if valid_host(host):
            return host
        print("Enter the printer's hostname or IP address, for example 192.168.1.42.")


def prompt_user(default_user):
    user = input(f"SSH username [{default_user}]: ").strip() or default_user
    if not USERNAME_RE.fullmatch(user):
        raise SetupError("The SSH username contains unsupported characters.")
    return user


def latest_installable_release():
    request = urllib.request.Request(
        API_URL,
        headers={
            "Accept": "application/vnd.github+json",
            "User-Agent": USER_AGENT,
        },
    )
    try:
        with urllib.request.urlopen(request, timeout=20) as response:
            releases = json.load(response)
    except (OSError, urllib.error.URLError, json.JSONDecodeError) as exc:
        raise SetupError(f"Could not check GitHub releases: {exc}") from exc

    for release in releases:
        tag = release.get("tag_name", "")
        assets = {asset.get("name") for asset in release.get("assets", [])}
        if "install.sh" in assets and VERSION_RE.fullmatch(tag):
            return tag
    raise SetupError(
        "No published Q2C-LCARS release with an installer was found yet. "
        "Wait for the release build to finish and try again."
    )


def parse_args():
    parser = argparse.ArgumentParser(
        description="Install or uninstall Q2C-LCARS on a QIDI Q2/Q2C over SSH."
    )
    parser.add_argument(
        "--host",
        help="printer hostname or IP address (otherwise prompted)",
    )
    parser.add_argument(
        "--user",
        default="mks",
        help="SSH username (default: mks)",
    )
    parser.add_argument(
        "--version",
        help="release tag to install (default: newest published release)",
    )
    parser.add_argument(
        "--uninstall",
        action="store_true",
        help="restore the stock QIDI touchscreen",
    )
    parser.add_argument(
        "--yes",
        action="store_true",
        help="skip the local confirmation prompt",
    )
    return parser.parse_args()


def main():
    args = parse_args()

    host = args.host.strip() if args.host else prompt_host()
    if not valid_host(host):
        raise SetupError("Enter a valid printer hostname or IP address.")

    user = args.user.strip()
    if not USERNAME_RE.fullmatch(user):
        raise SetupError("The SSH username contains unsupported characters.")

    ssh = shutil.which("ssh")
    if not ssh:
        raise SetupError(
            "OpenSSH 'ssh' was not found. Install or enable the OpenSSH client, "
            "then open a new terminal and try again."
        )

    if args.version:
        if not VERSION_RE.fullmatch(args.version):
            raise SetupError("The release tag must look like v0.1.0 or v0.1.0-beta.1.")
        version = args.version
    else:
        version = latest_installable_release()

    asset_url = (
        f"https://github.com/{REPOSITORY}/releases/download/{version}/install.sh"
    )
    installer_args = ["--version", version]
    action = "restore the stock QIDI touchscreen" if args.uninstall else "install LCARS"
    if args.uninstall:
        installer_args.append("--uninstall")

    quoted_args = " ".join(shlex.quote(value) for value in installer_args)
    remote_command = (
        "set -e; "
        "tmp=$(mktemp); "
        "trap 'rm -f \"$tmp\"' EXIT; "
        f"curl -fsSL --connect-timeout 15 {shlex.quote(asset_url)} -o \"$tmp\"; "
        f"sh \"$tmp\" {quoted_args}"
    )

    destination = f"{user}@{host}"
    print(f"\nRelease: {version}")
    print(f"Printer: {destination}")
    print(f"Action:  {action}")
    print("SSH may ask you to verify the printer's host key or enter your SSH password.")
    if not args.yes:
        answer = input("Continue? [y/N] ").strip().lower()
        if answer not in {"y", "yes"}:
            print("Cancelled; the printer was not changed.")
            return 0

    try:
        result = subprocess.run(
            [ssh, "-tt", "-o", "ConnectTimeout=10", destination, remote_command],
            check=False,
        )
    except OSError as exc:
        raise SetupError(f"Could not start ssh: {exc}") from exc

    if result.returncode:
        print(f"\nThe remote command exited with status {result.returncode}.", file=sys.stderr)
    return result.returncode


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (SetupError, EOFError, KeyboardInterrupt) as exc:
        if isinstance(exc, KeyboardInterrupt):
            print("\nCancelled.")
            sys.exit(130)
        print(f"Error: {exc}", file=sys.stderr)
        sys.exit(1)
