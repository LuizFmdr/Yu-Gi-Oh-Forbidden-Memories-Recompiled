#!/usr/bin/env bash
# Run the native tests in a temporary directory on one explicit emulator.
set -euo pipefail
if [[ ! ${1:-} =~ ^emulator-[0-9]+$ ]]; then
    echo "Usage: $0 emulator-SERIAL" >&2
    exit 2
fi
cd "$(dirname "$0")"
serial=$1
remote=$(adb -s "$serial" shell 'mktemp -d /data/local/tmp/tcg2005.XXXXXXXX')
[[ $remote =~ ^/data/local/tmp/tcg2005\.[a-zA-Z0-9]+$ ]] || exit 1
trap 'adb -s "$serial" shell "rm -rf $remote"' EXIT
python3 android_test_payload.py | adb -s "$serial" shell -T "cd $remote && tar -xf -"
adb -s "$serial" shell "set -e
cd $remote
export LD_LIBRARY_PATH=./android
./android/duel-test duel.tsv historical
./android/rules-test duel.tsv scripts historical
mkdir profile
./android/profile-test duel.tsv retail.tsv profile historical"
