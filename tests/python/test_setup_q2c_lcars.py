# SPDX-License-Identifier: GPL-3.0-or-later
"""setup_q2c_lcars.py: which SSH login names it tries, and when it moves on."""

import importlib.util
import subprocess
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]


@pytest.fixture
def setup(monkeypatch):
    spec = importlib.util.spec_from_file_location("setup_q2c_lcars", ROOT / "setup_q2c_lcars.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    monkeypatch.setattr(module.shutil, "which", lambda name: "/usr/bin/ssh")
    monkeypatch.setattr(module, "latest_installable_release", lambda: "v0.1.0-beta.2")
    return module


def run_with(setup, monkeypatch, argv, exit_codes):
    """Run main() with ssh exiting with each code in turn; return the logins tried."""
    tried = []
    codes = iter(exit_codes)

    def fake_run(cmd, check):
        tried.append(cmd[-2].split("@")[0])
        return subprocess.CompletedProcess(cmd, next(codes))

    monkeypatch.setattr(setup.subprocess, "run", fake_run)
    monkeypatch.setattr("sys.argv", ["setup_q2c_lcars.py", "--host", "192.168.1.42", "--yes", *argv])
    return setup.main(), tried


def test_tries_qidi_first_and_stops_when_it_works(setup, monkeypatch):
    rc, tried = run_with(setup, monkeypatch, [], [0])
    assert rc == 0
    assert tried == ["qidi"]


def test_falls_back_to_mks_when_qidi_login_fails(setup, monkeypatch):
    rc, tried = run_with(setup, monkeypatch, [], [255, 0])
    assert rc == 0
    assert tried == ["qidi", "mks"]


def test_reports_failure_when_neither_login_works(setup, monkeypatch):
    rc, tried = run_with(setup, monkeypatch, [], [255, 255])
    assert rc == 255
    assert tried == ["qidi", "mks"]


def test_an_installer_error_is_not_retried_as_another_login(setup, monkeypatch):
    # ssh logged in and the installer itself failed: trying mks would run it twice.
    rc, tried = run_with(setup, monkeypatch, [], [1])
    assert rc == 1
    assert tried == ["qidi"]


def test_an_explicit_user_is_the_only_one_tried(setup, monkeypatch):
    rc, tried = run_with(setup, monkeypatch, ["--user", "mks"], [255])
    assert rc == 255
    assert tried == ["mks"]
