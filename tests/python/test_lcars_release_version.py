# SPDX-License-Identifier: GPL-3.0-or-later
"""scripts/lcars_release_version.py: the Q2C-LCARS release number."""
import importlib.util
import subprocess
import sys
from pathlib import Path

import pytest

SCRIPT = Path(__file__).resolve().parents[2] / "scripts" / "lcars_release_version.py"


def load_module():
    spec = importlib.util.spec_from_file_location("lcars_release_version", SCRIPT)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def git(cwd, *args):
    subprocess.run(["git", *args], cwd=cwd, check=True, capture_output=True, text=True)


def make_repo(path, commits):
    path.mkdir()
    git(path, "init", "-q", "-b", "main")
    git(path, "config", "user.email", "t@example.com")
    git(path, "config", "user.name", "t")
    for n in range(commits):
        (path / "f.txt").write_text(str(n))
        git(path, "add", "f.txt")
        git(path, "commit", "-q", "-m", f"c{n}")
    return path


def run(cwd, *args):
    return subprocess.run([sys.executable, str(SCRIPT), *args], cwd=cwd,
                          capture_output=True, text=True)


def test_release_version_counts_commits_on_the_1_3_line():
    assert load_module().release_version(57) == "1.3.57"


def test_release_version_refuses_an_empty_history():
    with pytest.raises(ValueError):
        load_module().release_version(0)


def test_prints_the_version_for_the_checkout(tmp_path):
    repo = make_repo(tmp_path / "repo", 3)
    result = run(repo)
    assert result.returncode == 0, result.stderr
    assert result.stdout.strip() == "1.3.3"


def test_write_puts_the_version_in_the_file(tmp_path):
    repo = make_repo(tmp_path / "repo", 2)
    result = run(repo, "--write", "VERSION.txt")
    assert result.returncode == 0, result.stderr
    assert (repo / "VERSION.txt").read_text() == "1.3.2\n"


def test_a_shallow_clone_is_refused(tmp_path):
    origin = make_repo(tmp_path / "origin", 3)
    shallow = tmp_path / "shallow"
    subprocess.run(["git", "clone", "-q", "--depth", "1", origin.as_uri(), str(shallow)],
                   check=True, capture_output=True)
    result = run(shallow)
    assert result.returncode == 1
    assert "fetch-depth" in result.stderr
    assert result.stdout == ""
