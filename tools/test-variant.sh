#!/usr/bin/env bash
# Run MicroPython's tests for one build: on the host build, the reference, then the ones that pass there on
# emulated Panos. Exits non-zero if a test that passes on the host fails on Panos, other than the known differences.
#
#     tools/test-variant.sh VARIANT [OUT_DIRPATH]
#
# The slow tests (tools/panos-test.py's SLOW_TESTS) are left out on Panos unless PANOS_SLOW_TESTS is set, as CI sets
# it for a release.
#
# Results go to OUT_DIRPATH (default build/test-VARIANT): host/ from run-tests.py, panos/ from panos-test.py, and
# their logs. The tests that import unittest are left out, as the port has no unittest module.
set -euo pipefail

variant=$1
root_dirpath=$(cd "$(dirname "$0")/.." && pwd)
out_dirpath=$(mkdir -p "${2:-$root_dirpath/build/test-$variant}" && cd "${2:-$root_dirpath/build/test-$variant}" && pwd)

case $variant in
    minimal) test_dirnames="basics" ;;
    core) test_dirnames="basics micropython misc stress io" ;;
    float) test_dirnames="basics micropython misc stress io float" ;;
    extra) test_dirnames="basics micropython misc stress io float extmod" ;;
    *) echo "test-variant: no variant $variant" >&2; exit 2 ;;
esac

make -C "$root_dirpath/ports/panos" TARGET=host VARIANT="$variant" -j4
make -C "$root_dirpath/ports/panos" TARGET=panos VARIANT="$variant" -j4

cd "$root_dirpath/micropython/tests"
excludes=()
# shellcheck disable=SC2046  # the test files' names have no spaces
for filepath in $(grep -l "import unittest" $(for d in $test_dirnames; do echo "$d"/*.py; done)); do
    excludes+=(-e "$(basename "$filepath")")
done
# run-tests.py fails when any test fails on the host; those are left out on Panos, so carry on
MICROPY_MICROPYTHON="$root_dirpath/ports/panos/build-host-$variant/micropython" \
    ./run-tests.py -r "$out_dirpath/host" -d $test_dirnames "${excludes[@]}" > "$out_dirpath/host.log" 2>&1 || true
grep -E "tests (performed|passed)" "$out_dirpath/host.log"
test -f "$out_dirpath/host/_results.json"

cd "$root_dirpath"
status=0
VARIANT=$variant uv run python tools/panos-test.py --passed "$out_dirpath/host/_results.json" \
    --work "$out_dirpath/panos" --timeout 1800 ${PANOS_SLOW_TESTS:+--slow} > "$out_dirpath/panos.log" 2>&1 || status=$?
grep -a -E "^(fail|timeout)|^known difference| tests: " "$out_dirpath/panos.log" || true
exit $status
