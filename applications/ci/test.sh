#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
trap 'rm -f "$out/prediction"; rmdir "$out"' EXIT
"${CXX:-c++}" -std=c++20 -Wall -Wextra -Werror -Isrc test/crossfolio/PredictionTest.cpp -o "$out/prediction"
"$out/prediction"
for app in crossfolio-todo crossfolio-home; do
  (
    cd "applications/$app"
    cargo fmt --check
    cargo clippy --locked --release -- -D warnings
    (cd tests/unit && cargo test --locked)
    dsn build --locked --test
    dsn test --locked --no-build
    dsn check
  )
done
