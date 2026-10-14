#!/usr/bin/env bash
# Build the probes in the Lima VM that has the PS5 payload SDK.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
exec limactl shell "${PS5LOOP_VM:-ps5}" -- bash -lc 'cd "$1"; shift; for c in "$HOME/ps5-payload-sdk" /usr/local/ps5-payload-sdk /opt/ps5-payload-sdk; do [ -x "$c/bin/prospero-clang" ] && export PS5_PAYLOAD_SDK=$c && break; done; make "$@"' _ "$here" "$@"
