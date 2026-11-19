#!/usr/bin/env bash
set -euo pipefail

range=${1:?usage: check_git_history.sh START..END}
root=$(git rev-parse --show-toplevel)
message_file=$(mktemp)
commits_file=$(mktemp)
trap 'rm -f "$message_file" "$commits_file"' EXIT

if ! git rev-list --reverse "$range" > "$commits_file" 2>/dev/null; then
    printf 'Cannot check commit messages: %s names a commit missing from this checkout.\n' \
        "$range" >&2
    exit 1
fi

while IFS= read -r commit; do
    parent_count=$(git show -s --format=%P "$commit" | wc -w)
    (( parent_count > 1 )) && continue
    # Dependabot writes its own subject and body; the policy cannot shape them.
    author_email=$(git show -s --format=%ae "$commit")
    case "$author_email" in
        *'dependabot[bot]@users.noreply.github.com') continue ;;
    esac
    git show -s --format=%B "$commit" > "$message_file"
    if ! "$root/.githooks/check_commit_message.sh" "$message_file"; then
        printf 'Invalid commit: %s\n' "$commit" >&2
        exit 1
    fi
done < "$commits_file"
