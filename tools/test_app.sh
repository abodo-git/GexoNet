#!/usr/bin/env bash
# Run the Flutter tests the way the Linux gate runs them.
#
# The goldens are rendered in UTC. Run this from a machine in any timezone and
# the history axis and the dashboard's "today" come out the same as the gate's;
# run plain `flutter test` in Cairo and two goldens differ by a few pixels with
# no explanation in the diff.
set -euo pipefail
cd "$(dirname "$0")/../app"
TZ=UTC flutter test "$@"
