#!/usr/bin/env bash
# Project: IFJ26 to IFJcode26 Compiler
# File: run.sh
# Author: Šimon Vraňan (xvranas00)
# Description: Black-box end-to-end tests: compiles every test program with
#              ./ifj26, runs the generated IFJcode26 in ic26int and checks
#              the compiler exit code, the interpreter exit code and stdout.
# AI use: This script and every test program in tests/blackbox/ were generated
#         with Claude Opus 5.5, prompt: "vytvor blackbox testy podla
#         specifikacie, E2e testy ktore pouziju interpreter, skontroluju exit
#         code compilera, potom interpretera a potom stdout pripadne,
#         nenahraduj moje testy"
#
# Layout: tests/blackbox/<group>/<name>.<compiler>[.<interpreter>].ifj26
#   <compiler>    expected exit code of ./ifj26
#   <interpreter> expected exit code of ic26int (default 0), only used
#                 when <compiler> is 0
#   <name>.in     optional stdin for the interpreted program
#   <name>.out    optional expected stdout of the interpreted program
#                 (compared byte for byte when present)
# <name> must not contain a dot.
#
# Usage: tests/blackbox/run.sh [-v] [path-substring...]
#   -v                 also print passing tests
#   path-substring     run only tests whose path contains one of them
# Environment: IFJ26 (compiler, default ./ifj26), IC26INT (interpreter,
#              default ic26int from PATH), TIMEOUT (seconds, default 5)

cd "$(dirname "$0")/../.." || exit 99

BIN=${IFJ26:-./ifj26}
INT=${IC26INT:-ic26int}
LIMIT=${TIMEOUT:-5}
verbose=0
if [ "$1" = "-v" ]; then
  verbose=1
  shift
fi

if [ ! -x "$BIN" ]; then
  echo "compiler $BIN not found, run make first" >&2
  exit 99
fi
if ! command -v "$INT" >/dev/null 2>&1; then
  echo "interpreter $INT not found, set IC26INT=/path/to/ic26int" >&2
  exit 99
fi

tmp=$(mktemp -d) || exit 99
trap 'rm -rf "$tmp"' EXIT

pass=0
fail=0

# report_fail <test> <message> [file to show]
report_fail() {
  fail=$((fail + 1))
  echo "FAIL $1: $2"
  if [ -n "$3" ] && [ -s "$3" ]; then
    head -n 10 "$3" | sed 's/^/     /'
  fi
}

# describe <exit code>: adds a hint for timeouts
describe() {
  if [ "$1" -eq 124 ]; then
    echo "$1 (timeout after ${LIMIT}s)"
  else
    echo "$1"
  fi
}

for f in tests/blackbox/*/*.ifj26; do
  if [ $# -gt 0 ]; then
    match=0
    for pattern in "$@"; do
      case "$f" in *"$pattern"*) match=1 ;; esac
    done
    [ "$match" -eq 1 ] || continue
  fi

  dir=$(dirname "$f")
  file=$(basename "$f" .ifj26)
  name=${file%%.*}
  codes=${file#*.}
  expected_cc=${codes%%.*}
  if [ "$codes" = "$expected_cc" ]; then
    expected_rc=0
  else
    expected_rc=${codes#*.}
  fi
  input="$dir/$name.in"
  [ -f "$input" ] || input=/dev/null
  expected_out="$dir/$name.out"

  # 1) compiler exit code
  timeout "$LIMIT" "$BIN" <"$f" >"$tmp/prog.code" 2>"$tmp/compiler.err"
  got=$?
  if [ "$got" -ne "$expected_cc" ]; then
    report_fail "$f" "compiler exit code: expected $expected_cc, got $(describe "$got")" "$tmp/compiler.err"
    continue
  fi
  if [ "$expected_cc" -ne 0 ]; then
    pass=$((pass + 1))
    [ "$verbose" -eq 1 ] && echo "ok   $f"
    continue
  fi

  # generated code has to start with the header line
  if [ "$(head -n 1 "$tmp/prog.code")" != ".IFJcode26" ]; then
    report_fail "$f" "generated code does not start with .IFJcode26" "$tmp/prog.code"
    continue
  fi

  # 2) interpreter exit code
  timeout "$LIMIT" "$INT" "$tmp/prog.code" <"$input" >"$tmp/prog.out" 2>"$tmp/interpreter.err"
  got=$?
  if [ "$got" -ne "$expected_rc" ]; then
    report_fail "$f" "interpreter exit code: expected $expected_rc, got $(describe "$got")" "$tmp/interpreter.err"
    continue
  fi

  # 3) program stdout
  if [ -f "$expected_out" ] && ! cmp -s "$expected_out" "$tmp/prog.out"; then
    diff -u --label expected --label actual "$expected_out" "$tmp/prog.out" >"$tmp/diff"
    report_fail "$f" "stdout differs" "$tmp/diff"
    continue
  fi

  pass=$((pass + 1))
  [ "$verbose" -eq 1 ] && echo "ok   $f"
done

echo "blackbox: $pass passed, $fail failed"
[ "$fail" -eq 0 ]
