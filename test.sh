#!/bin/sh
set -eu
cd "$(dirname "$0")"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
for suite in report usb_motion travel ink route sleep link; do
  "${CXX:-c++}" -std=c++17 -Wall -Werror "${suite}_test.cpp" -o "$work/$suite"
  "$work/$suite"
  echo "$suite: passed"
done
python3 simulate.py
python3 reconnect_test.py
