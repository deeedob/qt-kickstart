"""Prepare and verify the same five downloads before and after publication."""

import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path


def filenames(app, version, sha):
    build = f"{app}-{version}-{sha[:7]}"
    public = f"{app}-{version}"
    return {
        f"{build}-Darwin-arm64.dmg": f"{public}-macOS-arm64.dmg",
        f"{build}-Windows-AMD64.zip": f"{public}-Windows-x64.zip",
        f"{build}-Linux-x86_64.AppImage": f"{public}-Linux-x86_64.AppImage",
        "android-build-release-signed.apk": f"{public}-Android-arm64.apk",
        "android-build-release.aab": f"{public}-Android-arm64.aab",
    }


def manifest(directory, app, version, sha, run):
    names = set(filenames(app, version, sha).values())
    if {p.name for p in directory.iterdir()} - {"manifest.json"} != names:
        raise ValueError("Unexpected or missing release files")
    hashes = {}
    for name in sorted(names):
        path = directory / name
        if path.is_symlink() or not path.is_file() or not path.stat().st_size:
            raise ValueError(f"Invalid download: {name}")
        hashes[name] = "sha256:" + hashlib.sha256(path.read_bytes()).hexdigest()
    return {"commit": sha, "version": version, "run": run, "files": hashes}


def bundle(packages, dist, app, version, sha, run):
    mapping = filenames(app, version, sha)
    paths = [p for p in packages.rglob("*") if p.is_file()]
    if sorted(p.name for p in paths) != sorted(mapping):
        raise ValueError(f"Expected one signed package set, got {[p.name for p in paths]}")
    dist.mkdir()
    for path in paths:
        shutil.copyfile(path, dist / mapping[path.name])
    data = manifest(dist, app, version, sha, run)
    (dist / "manifest.json").write_text(json.dumps(data, indent=2) + "\n")


def verify(dist, app, version, sha, run):
    data = json.loads((dist / "manifest.json").read_text())
    if data != manifest(dist, app, version, sha, run):
        raise ValueError("Release content or provenance mismatch")


def gh(*args):
    return subprocess.check_output(["gh", *args], text=True).strip()


def check_review(sha, branch, tree, required):
    repo = "repos/{owner}/{repo}"
    pulls = json.loads(gh("api", f"{repo}/commits/{sha}/pulls"))
    head = next((pr["head"]["sha"] for pr in pulls if pr["merged_at"]
                 and pr["merge_commit_sha"] == sha and pr["base"]["ref"] == branch), None)
    if not head or gh("api", f"{repo}/git/commits/{head}", "--jq", ".tree.sha") != tree:
        raise ValueError("Tag must match the contents of a merged pull request")
    runs = json.loads(gh("api", f"{repo}/commits/{head}/check-runs?per_page=100"))["check_runs"]
    passed = {run["name"] for run in runs
              if run["app"]["id"] == 15368 and run["conclusion"] == "success"}
    if missing := required - passed:
        raise ValueError(f"Missing successful PR checks: {sorted(missing)}")


def check_tag(tag, sha):
    current = gh("api", f"repos/{{owner}}/{{repo}}/commits/{tag}", "--jq", ".sha")
    if current != sha:
        raise ValueError("Tag changed during release preparation")


def publish(dist, app, version, sha, run):
    tag = "v" + version
    verify(dist, app, version, sha, run)
    notes = Path(".github/release-notes") / f"{tag}.md"
    if not notes.is_file() or not notes.read_text().strip():
        raise ValueError(f"Missing notes: {notes}")
    check_tag(tag, sha)
    # A failed create must never fall back to replacing existing downloads.
    gh("release", "create", tag, "--draft", "--verify-tag", "--title", f"{app} {version}",
       "--notes-file", str(notes), *map(str, dist.iterdir()))
    verify_remote(dist, tag)
    check_tag(tag, sha)
    gh("release", "edit", tag, "--draft=false")
    verify_remote(dist, tag)


def verify_remote(dist, tag):
    assets = json.loads(gh("release", "view", tag, "--json", "assets"))["assets"]
    expected = {p.name: "sha256:" + hashlib.sha256(p.read_bytes()).hexdigest() for p in dist.iterdir()}
    if len(assets) != len(expected) or {a["name"]: a["digest"] for a in assets} != expected:
        raise ValueError("Published assets differ from the verified bundle")


def main():
    command = sys.argv[1]
    sha = os.environ["GITHUB_SHA"]
    project = re.search(r"^project\((\w+)\s+VERSION (\d+\.\d+\.\d+)\b",
                        Path("CMakeLists.txt").read_text(), re.MULTILINE)
    app, version = project.groups()
    tag = "v" + version
    dist = Path("dist")
    if command == "bundle":
        bundle(Path("packages"), dist, app, version, sha, os.environ["GITHUB_RUN_ID"])
        print((dist / "manifest.json").read_text())
        return
    if os.environ["GITHUB_REF"] != "refs/tags/" + tag:
        raise ValueError("The tag must match the CMake project version")
    check_tag(tag, sha)
    if command == "preflight":
        return
    if command == "review":
        required = {"CI", "Git policy"}
        if Path(".github/workflows/docs.yml").exists():
            required.add("Guide")
        tree = subprocess.check_output(["git", "rev-parse", "HEAD^{tree}"], text=True).strip()
        check_review(sha, os.environ["DEFAULT_BRANCH"], tree, required)
        return
    if command == "audit":
        gh("release", "download", tag, "--dir", str(dist))
        run = json.loads((dist / "manifest.json").read_text())["run"]
        verify(dist, app, version, sha, run)
        verify_remote(dist, tag)
    elif command == "publish":
        publish(dist, app, version, sha, os.environ["BUILD_RUN"])
    else:
        raise ValueError(command)


if __name__ == "__main__":
    main()
