#!/usr/bin/env bash
# The quality gate. Every change must pass it before it is committed.
#
#   tools/check.sh           host tests, screen previews, firmware builds for every env, safety checks
#   tools/check.sh --quick   host tests and safety checks only (seconds instead of minutes)
#
# Exit code 0 means every check passed. The last lines of output are a summary meant to be pasted
# into a review. Set PIO to choose a PlatformIO binary (default: .venv/bin/pio if present, else `pio` on PATH).
set -uo pipefail

cd "$(dirname "$0")/.." || exit 2
if [[ -z ${PIO:-} ]]; then
    if [[ -x .venv/bin/pio ]]; then PIO=.venv/bin/pio; else PIO=pio; fi
fi
QUICK=0
[[ ${1:-} == --quick ]] && QUICK=1

results=()
failed=0
step() { # name, command...
    local name=$1
    shift
    echo "==> $name"
    if "$@"; then
        results+=("PASS  $name")
    else
        results+=("FAIL  $name")
        failed=1
    fi
}

# 1. Host tests: the glucose model, Nightscout parsing and any other pure C++ logic.
step "host tests" make -s -C test/host test

# 2. Safety checks on the source.
no_secrets() {
    # A string literal assigned to anything named like a password, token or key, other than "".
    if grep -rnEi '(password|passwd|token|secret|apikey|api_key)[A-Za-z_]*\s*=\s*"[^"]+"' src include \
        --include='*.h' --include='*.cpp' | grep -v 'PortalHtml.h' |
        grep -vF 'DEFAULT_HOTSPOT_PASSWORD = "glucocube";'; then
        echo "Possible hard-coded secret (above)."
        return 1
    fi
}
no_secret_logging() {
    # Settings fields that hold passwords must never reach Serial or a log line.
    if grep -rnE 'Serial\.(print|printf|println).*(Password|password)' src; then
        echo "A password may be printed to the serial port (above)."
        return 1
    fi
}
no_new_hosts() {
    # The glucose site is typed into the settings page, so no remote host is built into the firmware.
    local found
    found=$(grep -rhoE 'https?://[A-Za-z0-9.-]+' src include | sort -u |
        grep -vE '://(example\.com|192\.168\.4\.1|glucocube\.local|www\.w3\.org)$' || true)
    if [[ -n $found ]]; then
        echo "Unexpected hosts in the firmware: $found"
        return 1
    fi
}
step "no hard-coded secrets" no_secrets
step "no passwords in serial output" no_secret_logging
step "no built-in remote hosts" no_new_hosts
step "no whitespace errors in the diff" git diff --check

if [[ $QUICK -eq 0 ]]; then
    # 3. Screen previews from the real drawing code (PNG files in test/host/build).
    step "screen previews" make -s -C test/host preview

    # 4. Every firmware env in platformio.ini (and platformio.local.ini) must build.
    for env in $(grep -hoE '^\[env:[A-Za-z0-9_]+\]' platformio.ini | sed -E 's/\[env:(.*)\]/\1/'); do
        step "build $env" "$PIO" run -s -e "$env"
        sizes=$("$PIO" run -e "$env" 2>/dev/null | grep -E '^(RAM|Flash):' | tr -s ' ' | tr '\n' ' ')
        [[ -n $sizes ]] && results+=("      $env: $sizes")
    done
fi

echo
echo "===== check.sh summary ($(git rev-parse --short HEAD 2>/dev/null)$(git diff --quiet || echo ' + uncommitted changes')) ====="
printf '%s\n' "${results[@]}"
if [[ $failed -eq 0 ]]; then echo "ALL CHECKS PASSED"; else echo "SOME CHECKS FAILED"; fi
exit $failed
