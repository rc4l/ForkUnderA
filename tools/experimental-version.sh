#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 rc4l

# [rc4l] Prints the next experimental version of one tag line, <newest stable this commit holds>.<LABEL>.<number>, as in v0.3.2.CROSSPLAY.0.
#
#   bash tools/experimental-version.sh v CROSSPLAY                    -> v0.3.2.CROSSPLAY.0
#   bash tools/experimental-version.sh server-registry-v CROSSPLAY    -> server-registry-v0.1.6.CROSSPLAY.0
#
# [rc4l] The number counts up from 0 for each stable version and label, read from the tags already made, so no two builds share a name.
# [rc4l] Every reader of these names (the server browser, the updater, the stable-build check) relies on the label starting with a letter after the numbers.
set -euo pipefail
# [rc4l] The C locale, so [A-Z] below means the 26 capitals and nothing a locale sorts between them.
export LC_ALL=C

prefix="${1:?usage: experimental-version.sh <tag prefix> <LABEL>}"
label="${2-}"

# [rc4l] Capitals only, so a label can never hold the -<count>-g<hash> that git describe adds past a tag and a reader looking for it would cut short.
if ! [[ "$label" =~ ^[A-Z][A-Z0-9-]{0,15}$ ]]; then
	echo "'${label}' is not a label: capital letters, digits and dashes, starting with a letter, at most 16 characters" >&2
	exit 2
fi

base="$(git tag -l --merged HEAD "${prefix}[0-9]*" | grep -E "^${prefix}[0-9]+\.[0-9]+\.[0-9]+\$" | sort -V | tail -n1 || true)"
base="${base:-${prefix}0.0.0}"

last="$(git tag -l "${base}.${label}.*" | awk -v p="${base}.${label}." '
	index($0, p) == 1 {
		n = substr($0, length(p) + 1)
		if (n ~ /^[0-9]+$/ && (max == "" || n + 0 > max)) max = n + 0
	}
	END { print max }')"

printf '%s.%s.%s\n' "$base" "$label" "$(( ${last:--1} + 1 ))"
