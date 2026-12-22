"""Route the full PR and reject unexpected skips in required CI."""

import os
import subprocess
import sys


def docs_only(paths):
    return bool(paths) and all(p.startswith("docs/") or p == "README.md" for p in paths)


def route():
    if os.environ["GITHUB_EVENT_NAME"] != "pull_request":
        return "strict"
    base = os.environ["BASE"]
    head = os.environ["HEAD_SHA"]
    try:
        base = subprocess.check_output(["git", "merge-base", base, head], text=True).strip()
        names = subprocess.check_output(["git", "diff", "--no-renames", "--name-only", "-z",
                                         base, head, "--"])
        if docs_only(os.fsdecode(names).split("\0")[:-1]):
            return "docs"
    except subprocess.CalledProcessError:
        print("::warning::Cannot determine the full change range; building all targets.", file=sys.stderr)
    return "strict"


def passed(mode, desktop, android, sanitizer):
    expected = {"docs": ("skipped", "skipped", "skipped"),
                "strict": ("success", "success", "success")}
    return expected.get(mode) == (desktop, android, sanitizer)


if __name__ == "__main__":
    if len(sys.argv) == 1:
        print("mode=" + route())
    else:
        sys.exit(not passed(*sys.argv[1:]))
