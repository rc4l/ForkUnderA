#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 rc4l

# [rc4l] Prints the next experimental version of one tag line, <newest stable this commit holds>.<series>.<number>, as in v0.3.2.crossplay.0.
#
#   bash tools/experimental-version.sh v crossplay                    -> v0.3.2.crossplay.0
#   bash tools/experimental-version.sh server-registry-v crossplay    -> server-registry-v0.1.6.crossplay.0
#
# [rc4l] The number counts up from 0 for each stable version and series, read from the tags already made, so no two builds share a name.
# [rc4l] Every reader of these names (the server browser, the updater, the stable-build check) relies on the series starting with a letter after the numbers.
set -euo pipefail

prefix="${1:?usage: experimental-version.sh <tag prefix> <series>}"
raw="${2:?usage: experimental-version.sh <tag prefix> <series>}"

# [rc4l] Lowercase so Crossplay and crossplay are one series, and a branch name's slashes become hyphens.
series="$(printf '%s' "$raw" | tr '[:upper:]' '[:lower:]' | sed -E 's#[^a-z0-9-]+#-#g; s#^[^a-z]+##; s#-+$##')"

# [rc4l] git describe marks commits past a tag with -<count>-g<hash>, so a series holding that shape could be cut short by a reader that looks for it.
if [ -z "$series" ] || [ "${#series}" -gt 32 ] || printf '%s' "$series" | grep -Eq -- '-[0-9]+-g'; then
	echo "'${raw}' does not make a series name: letters, digits and hyphens, starting with a letter, at most 32 characters, and no -<number>-g in it" >&2
	exit 2
fi

base="$(git tag -l --merged HEAD "${prefix}[0-9]*" | grep -E "^${prefix}[0-9]+\.[0-9]+\.[0-9]+\$" | sort -V | tail -n1 || true)"
base="${base:-${prefix}0.0.0}"

last="$(git tag -l "${base}.${series}.*" | awk -v p="${base}.${series}." '
	index($0, p) == 1 {
		n = substr($0, length(p) + 1)
		if (n ~ /^[0-9]+$/ && (max == "" || n + 0 > max)) max = n + 0
	}
	END { print max }')"

printf '%s.%s.%s\n' "$base" "$series" "$(( ${last:--1} + 1 ))"
