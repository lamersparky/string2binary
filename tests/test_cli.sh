#!/usr/bin/env bash
set -euo pipefail

BIN="${1:-./build/string2binary}"
if [[ ! -x "$BIN" ]]; then
    printf 'FAIL: executable not found: %s\n' "$BIN" >&2
    exit 1
fi
TMP_DIR="$(mktemp -d)"
trap 'rm -rf "$TMP_DIR"' EXIT
PASS=0

pass() {
    printf 'PASS: %s\n' "$1"
    PASS=$((PASS + 1))
}
fail() {
    printf 'FAIL: %s\n' "$1" >&2
    exit 1
}

"$BIN" --help >"$TMP_DIR/help"
grep -q '^Usage: string2binary' "$TMP_DIR/help" && pass '--help prints usage' || fail '--help prints usage'
"$BIN" --version >"$TMP_DIR/version"
grep -qx 'string2binary 1.0.0' "$TMP_DIR/version" && pass '--version prints program and version' || fail '--version prints program and version'

"$BIN" --no-color 'Hi' >"$TMP_DIR/ascii"
grep -qx '01001000 01101001' "$TMP_DIR/ascii" && pass 'ASCII positional conversion' || fail 'ASCII positional conversion'

"$BIN" --no-color --text '' >"$TMP_DIR/empty"
[[ "$(wc -c < "$TMP_DIR/empty")" -eq 1 ]] && [[ -z "$(cat "$TMP_DIR/empty")" ]] && pass 'empty string conversion' || fail 'empty string conversion'

printf '\303\251\n' | "$BIN" --no-color >"$TMP_DIR/utf8"
grep -qx '11000011 10101001' "$TMP_DIR/utf8" && pass 'UTF-8 input is converted byte-by-byte' || fail 'UTF-8 input is converted byte-by-byte'

printf 'A B\n' | "$BIN" --no-color >"$TMP_DIR/stdin"
grep -qx '01000001 00100000 01000010' "$TMP_DIR/stdin" && pass 'stdin line conversion preserves spaces' || fail 'stdin line conversion preserves spaces'
printf 'Z' | "$BIN" --no-color >"$TMP_DIR/no-newline"
grep -qx '01011010' "$TMP_DIR/no-newline" && pass 'stdin final line without newline is accepted' || fail 'stdin final line without newline is accepted'

"$BIN" --no-color --text '--leading-dash' >"$TMP_DIR/dash"
grep -q '^00101101' "$TMP_DIR/dash" && pass '--text accepts leading dashes' || fail '--text accepts leading dashes'

"$BIN" --no-color -- '--leading-dash' >"$TMP_DIR/dash2"
grep -q '^00101101' "$TMP_DIR/dash2" && pass '-- terminates option parsing' || fail '-- terminates option parsing'

if "$BIN" --no-color one two >"$TMP_DIR/out" 2>"$TMP_DIR/err"; then fail 'multiple positional arguments are rejected'; fi
grep -q 'only one STRING' "$TMP_DIR/err" && pass 'multiple positional arguments are rejected' || fail 'multiple positional arguments are rejected'

if "$BIN" --text >"$TMP_DIR/out" 2>"$TMP_DIR/err"; then fail 'missing --text argument is rejected'; fi
grep -q 'requires a STRING' "$TMP_DIR/err" && pass 'missing --text argument is rejected' || fail 'missing --text argument is rejected'

if "$BIN" --unknown >"$TMP_DIR/out" 2>"$TMP_DIR/err"; then fail 'unknown option is rejected'; fi
grep -q 'unknown option' "$TMP_DIR/err" && pass 'unknown option is rejected' || fail 'unknown option is rejected'

if "$BIN" --no-color </dev/null >"$TMP_DIR/out" 2>"$TMP_DIR/err"; then fail 'empty stdin is rejected'; fi
grep -q 'no input received' "$TMP_DIR/err" && pass 'empty stdin reports a useful error' || fail 'empty stdin reports a useful error'

if head -c 65537 /dev/zero | tr '\0' x | "$BIN" --no-color >"$TMP_DIR/out" 2>"$TMP_DIR/err"; then fail 'oversized stdin is rejected'; fi
grep -q 'exceeds the 65536-byte limit' "$TMP_DIR/err" && pass 'oversized stdin is rejected safely' || fail 'oversized stdin is rejected safely'

head -c 65536 /dev/zero | tr '\0' x | "$BIN" --no-color >/dev/null && pass 'maximum allowed stdin length is accepted' || fail 'maximum allowed stdin length is accepted'

if "$BIN" --no-color "$(head -c 65537 /dev/zero | tr '\0' x)" >"$TMP_DIR/out" 2>"$TMP_DIR/err"; then fail 'oversized argument is rejected'; fi
grep -q 'exceeds the 65536-byte limit' "$TMP_DIR/err" && pass 'oversized argument is rejected' || fail 'oversized argument is rejected'

if grep -q $'\033' "$TMP_DIR/ascii"; then fail '--no-color emits no ANSI escapes'; else pass '--no-color emits no ANSI escapes'; fi

set +e
set -o pipefail
"$BIN" --no-color "$(head -c 65536 /dev/zero | tr '\0' x)" 2>"$TMP_DIR/pipe-err" | head -c 0 >/dev/null
PIPE_STATUS=$?
set +o pipefail
set -e
[[ "$PIPE_STATUS" -eq 3 ]] && grep -q 'failed to write binary output' "$TMP_DIR/pipe-err" && pass 'broken pipe is reported with an I/O error status' || fail 'broken pipe is reported with an I/O error status'

if command -v script >/dev/null 2>&1; then
    printf 'A\nquit\n' | TERM=xterm script -q -e -c "'$BIN'" /dev/null >"$TMP_DIR/pty" 2>&1
    grep -q '\[ SESSION CLOSED \]' "$TMP_DIR/pty" && pass 'interactive quit exits cleanly in a pseudo-terminal' || fail 'interactive quit exits cleanly in a pseudo-terminal'
    printf 'quit\n' | TERM=xterm script -q -e -c "'$BIN' --no-color" /dev/null >"$TMP_DIR/pty-nocolor" 2>&1
    grep -q '\[ SESSION CLOSED \]' "$TMP_DIR/pty-nocolor" && pass '--no-color preserves interactive mode' || fail '--no-color preserves interactive mode'
    if grep -q $'\033' "$TMP_DIR/pty-nocolor"; then fail '--no-color disables ANSI in a terminal'; else pass '--no-color disables ANSI in a terminal'; fi
    printf 'quit\n' | TERM=xterm script -q -e -c "'$BIN'" /dev/null >"$TMP_DIR/pty-color" 2>&1
    grep -q $'\033\[1;32m' "$TMP_DIR/pty-color" && pass 'terminal mode enables Matrix colors' || fail 'terminal mode enables Matrix colors'
    printf '\004' | TERM=xterm script -q -e -c "'$BIN' --no-color" /dev/null >"$TMP_DIR/pty-eof" 2>&1
    grep -q '\[ SESSION CLOSED \]' "$TMP_DIR/pty-eof" && pass 'terminal EOF closes the session cleanly' || fail 'terminal EOF closes the session cleanly'
else
    printf 'SKIP: interactive pseudo-terminal test (script utility unavailable)\n'
fi

printf '\n%d checks passed.\n' "$PASS"
