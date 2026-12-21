#!/usr/bin/env bash
set -euo pipefail

range=${1:?usage: check_git_history.sh START..END}
hooks=$(dirname "$0")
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
    if [[ ${GITHUB_ACTIONS:-} == true && $(git show -s --format=%ae "$commit") == '49699333+dependabot[bot]@users.noreply.github.com' ]]; then
        # A local author field is forgeable. Require GitHub's verified bot identity.
        if [[ $(gh api "repos/{owner}/{repo}/commits/$commit" --jq '.author.login == "dependabot[bot]" and .committer.login == "web-flow" and .commit.verification.verified') == true ]]; then
            continue
        fi
    fi
    git show -s --format=%B "$commit" > "$message_file"
    if ! "$hooks/check_commit_message.sh" "$message_file"; then
        printf 'Invalid commit: %s\n' "$commit" >&2
        exit 1
    fi
done < "$commits_file"
