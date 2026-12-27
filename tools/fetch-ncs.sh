#!/bin/sh
# Fetch the two Nordic repositories the Thingy:91's LTE build compiles from (#76),
# at nRF Connect SDK 3.2.4's revisions, into $NCS_DIR (env.sh). Not west projects:
# west would load both as Zephyr modules. Nordic 5-Clause licence: Nordic chips only.
set -eu
: "${NCS_DIR:?source ztoit env.sh first}"
fetch() { # name url revision paths...
  dir="$NCS_DIR/$1"; url=$2; rev=$3; shift 3
  if [ -e "$dir" ]; then
    have=$(git -C "$dir" rev-parse HEAD)
    [ "$have" = "$rev" ] || { echo "$dir is at $have, expected $rev" >&2; exit 1; }
    echo "$dir: already there"
    return
  fi
  git clone --quiet --filter=blob:none --no-checkout "$url" "$dir"
  git -C "$dir" sparse-checkout set "$@"
  git -C "$dir" checkout --quiet "$rev"
  echo "$dir: fetched"
}
mkdir -p "$NCS_DIR"
fetch nrf https://github.com/nrfconnect/sdk-nrf 4c3fc0d44534f387a2d623eb1c85cbd2ffc8bcb6 \
  lib/nrf_modem_lib include/modem
fetch nrfxlib https://github.com/nrfconnect/sdk-nrfxlib 015aa9b46f093e4f729763be03a4be9e89043bcc \
  nrf_modem crypto/nrf_cc310_platform
