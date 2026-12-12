#!/bin/sh
# Remove files created by scripts/install-dev.sh.
#
# Default: delete only build/stage/ inside the project.
# --user: requires HAR_ALLOW_SYSTEM_WRITE=1 and only removes paths listed
# in build/stage/USER_MANIFEST that are inside the user non-packaged
# add-ons directory. Refuses if the manifest is missing.
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

mode=stage
if [ "${1:-}" = "--user" ]; then
	mode=user
fi

if [ "$mode" = "stage" ]; then
	rm -rf build/stage
	echo "removed build/stage (staging only)"
	exit 0
fi

if [ "${HAR_ALLOW_SYSTEM_WRITE:-0}" != 1 ]; then
	echo "refusing --user without HAR_ALLOW_SYSTEM_WRITE=1" >&2
	exit 2
fi

manifest=build/stage/USER_MANIFEST
[ -f "$manifest" ] || { echo "no $manifest; nothing to roll back" >&2; exit 1; }

addons=$(finddir B_USER_NONPACKAGED_ADDONS_DIRECTORY)
prefix="$addons/input_server/methods/"

while IFS= read -r line; do
	case "$line" in
		\#*|"") continue ;;
	esac
	case "$line" in
		"$prefix"*)
			if [ -f "$line" ]; then
				rm -f "$line"
				echo "removed $line"
			fi
			;;
		*)
			echo "refusing to remove unexpected path: $line" >&2
			exit 1
			;;
	esac
done < "$manifest"

rm -f "$manifest"
echo "rollback complete; restart input_server or reboot using the"
echo "procedure verified for this machine."
