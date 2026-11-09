#!/usr/bin/env bash
# Project: IFJ26 to IFJcode26 Compiler
# File: run.sh
# Author: Tomáš Hvozdovič (xhvozdt00)
# Description: End-to-end tests, checks the exit code of ./ifj26 per program
# AI use: Generated with Claude Opus 5.5, prompt: "give me the run script for e2e tests"
# Please assume all tests are AI generated as well.
# Each test is tests/e2e/<group>/<name>.<code>.ifj26, where <code> is the
# expected exit code, e.g. lexical/unterminated_string.1.ifj26

cd "$(dirname "$0")/../.." || exit 99
BIN=./ifj26
pass=0
fail=0

for f in tests/e2e/*/*.ifj26; do
  expected="${f%.ifj26}"     # strip extension
  expected="${expected##*.}" # take the number before it
  "$BIN" <"$f" >/dev/null 2>/tmp/ifj26_e2e_err
  got=$?
  if [ "$got" -eq "$expected" ]; then
    pass=$((pass + 1))
  else
    fail=$((fail + 1))
    echo "FAIL $f: expected $expected, got $got"
    sed 's/^/     /' /tmp/ifj26_e2e_err
  fi
done

echo "e2e: $pass passed, $fail failed"
[ "$fail" -eq 0 ]