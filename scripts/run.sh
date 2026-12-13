#!/usr/bin/env bash
# Launch the overlay with the current desktop session's X credentials.
# Root is required for /proc/kcore and /proc/<pid>/pagemap.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BIN="$ROOT/fncheat"

if [[ ! -x "$BIN" ]]; then
    echo "run.sh: $BIN not found — build it first with 'make'" >&2
    exit 1
fi

XA="${XAUTHORITY:-}"
if [[ -z "$XA" || ! -r "$XA" ]]; then
    while IFS= read -r f; do
        [[ -r "$f" ]] && { XA="$f"; break; }
    done < <(ls -t /tmp/xauth_* 2>/dev/null || true)
fi
if [[ -z "$XA" || ! -r "$XA" ]]; then
    XA="$HOME/.Xauthority"
fi

DISP="${DISPLAY:-:0}"
echo "[run] DISPLAY=$DISP XAUTHORITY=$XA"
exec sudo env DISPLAY="$DISP" XAUTHORITY="$XA" "$BIN" "$@"
