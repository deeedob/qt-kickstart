"""Route whole push/PR ranges and reject unexpected skips in required CI."""

import os
import subprocess
import sys


def docs_only(paths):
    return bool(paths) and all(p.startswith("docs/") or p == "README.md" for p in paths)


def route():
    event = os.environ["GITHUB_EVENT_NAME"]
    if event == "workflow_dispatch":
        return "strict"
    base = os.environ["BASE"]
    head = os.environ["HEAD_SHA"]
    if base == "0" * 40:
        return "build"
    try:
        if event == "pull_request":
            base = subprocess.check_output(["git", "merge-base", base, head], text=True).strip()
        names = subprocess.check_output(["git", "diff", "--no-renames", "--name-only", "-z",
                                         base, head, "--"])
        if docs_only(os.fsdecode(names).split("\0")[:-1]):
            return "docs"
    except subprocess.CalledProcessError:
        print("::warning::Cannot determine the full change range; building all targets.", file=sys.stderr)
    return "strict" if event == "pull_request" else "build"


def passed(mode, desktop, android, sanitizer):
    expected = {"docs": ("skipped", "skipped", "skipped"),
                "build": ("success", "success", "skipped"),
                "strict": ("success", "success", "success")}
    return expected.get(mode) == (desktop, android, sanitizer)


if __name__ == "__main__":
    if len(sys.argv) == 1:
        print("mode=" + route())
    else:
        sys.exit(not passed(*sys.argv[1:]))
