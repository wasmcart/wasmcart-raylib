#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
scripts/build.sh
cc -std=c11 -Iplatform -I.deps/raylib-6.2/src test/party.c -o build/party-test
build/party-test
scripts/examples.sh
node test/run.mjs
