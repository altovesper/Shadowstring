#!/usr/bin/env bash
# Build the static site and upload it to /data/sites/shadowstring. No restart needed.
# Run from the repo root in Git Bash.
set -euo pipefail
host=arch-vps-public
cmake --preset web && cmake --build build-web
rm -rf site/play && mkdir -p site/play
cp build-web/index.html build-web/index.js build-web/index.wasm build-web/index.data site/play/
cp -r build-web/stream site/play/
tmp="$(mktemp -d)"
tar --force-local -czf "$tmp/shadowstring.tar.gz" -C site --exclude=./tools --exclude=./README.md .
scp "$tmp/shadowstring.tar.gz" "$host:/tmp/shadowstring.tar.gz"
rm -rf "$tmp"
ssh "$host" 'mkdir -p /data/sites/shadowstring && tar -xzf /tmp/shadowstring.tar.gz -C /data/sites/shadowstring && rm /tmp/shadowstring.tar.gz'
curl -s -o /dev/null -w "https://shadowstring.scripta.web.id/ %{http_code}\n" "https://shadowstring.scripta.web.id/"
