#!/usr/bin/env bash
# Run the native test binary in a temporary directory on one explicit emulator.
set -euo pipefail
if [[ ! ${1:-} =~ ^emulator-[0-9]+$ ]]; then
    echo "Usage: $0 emulator-SERIAL" >&2
    exit 2
fi
cd "$(dirname "$0")/../tmp/tcg2005"
serial=$1
remote=$(adb -s "$serial" shell 'mktemp -d /data/local/tmp/tcg2005.XXXXXXXX')
[[ $remote =~ ^/data/local/tmp/tcg2005\.[a-zA-Z0-9]+$ ]] || exit 1
trap 'adb -s "$serial" shell "rm -rf $remote"' EXIT
export COPYFILE_DISABLE=1
{
    printf '%s\n' android/duel-test android/libocgcore.so duel.tsv scripts/*.lua \
        scripts/unofficial/proc_unofficial.lua
    awk '$2 > 0 {print "scripts/official/c" $1 ".lua"}' duel.tsv | while read -r script; do
        if [[ -f $script ]]; then echo "$script"; fi
    done
} | tar -cf - -T - \
    | adb -s "$serial" shell -T "cd $remote && tar -xf -"
adb -s "$serial" shell "cd $remote && LD_LIBRARY_PATH=./android ./android/duel-test duel.tsv scripts"
