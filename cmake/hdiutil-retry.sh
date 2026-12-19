#!/bin/sh
# Runs hdiutil for CPack, retrying "Resource busy": right after macdeployqt, macOS can still
# hold the new files open (on CI runners often for seconds), and hdiutil then fails at random.
attempt=1
while :; do
    output=$(/usr/bin/hdiutil "$@" 2>&1) && { printf '%s\n' "$output"; exit 0; }
    printf '%s\n' "$output" >&2
    case "$output" in
        *"Resource busy"*) ;;
        *) exit 1 ;;
    esac
    [ "$attempt" -ge 5 ] && exit 1
    sleep $((attempt * 5))
    attempt=$((attempt + 1))
done
