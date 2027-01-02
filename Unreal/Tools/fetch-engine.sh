#!/usr/bin/env bash
# Unpacks a container image from ghcr.io straight into a folder.
# "docker pull" needs room for the compressed and unpacked engine at once,
# which does not fit on a GitHub runner. This streams each layer instead.
#
# usage: GHCR_USER=... GHCR_TOKEN=... fetch-engine.sh <owner/image> <tag> <folder>
set -euo pipefail
image=$1 tag=$2 root=$3
api=https://ghcr.io/v2/$image

bearer() {  # tokens expire within minutes, so take a new one for every request
  local reply
  if [ -n "${GHCR_TOKEN:-}" ]; then
    reply=$(curl -sS --retry 5 -K - "https://ghcr.io/token?service=ghcr.io&scope=repository:$image:pull" <<<"user = \"$GHCR_USER:$GHCR_TOKEN\"")
  else
    reply=$(curl -sS --retry 5 "https://ghcr.io/token?service=ghcr.io&scope=repository:$image:pull")
  fi
  jq -er .token <<<"$reply" || { echo "ghcr.io refused the sign-in for $image. Check that the token has read:packages, has not expired, and that its owner has joined the EpicGames organization." >&2; return 1; }
}

manifest() {
  curl -fsSL --retry 5 -K - "$api/manifests/$1" \
    -H "Accept: application/vnd.oci.image.index.v1+json, application/vnd.docker.distribution.manifest.list.v2+json, application/vnd.oci.image.manifest.v1+json, application/vnd.docker.distribution.manifest.v2+json" \
    <<<"header = \"Authorization: Bearer $token\""
}

token=$(bearer)
m=$(manifest "$tag")
if jq -e .manifests <<<"$m" >/dev/null; then
  m=$(manifest "$(jq -r 'first(.manifests[] | select(.platform.os == "linux" and .platform.architecture == "amd64")).digest' <<<"$m")")
fi
echo "$image:$tag is $(jq '[.layers[].size] | add / 1e9 * 10 | round / 10' <<<"$m") GB compressed, $(jq '.layers | length' <<<"$m") layers"

# Writes a layer out. When the line drops it carries on from there, because the layers are many gigabytes.
blob() {
  local got=0 note part
  note=$(mktemp)
  for _ in $(seq 12); do
    curl -fsL -r "$got-" -w '%{stderr}%{size_download}' -K - "$api/blobs/$1" <<<"header = \"Authorization: Bearer $(bearer)\"" 2>"$note" && return 0
    part=$(tr -dc 0-9 < "$note")
    got=$((got + ${part:-0}))
    echo "the line dropped after $got of $2 bytes" >&2
    [ "$got" -ge "$2" ] && return 0
    sleep 5
  done
  return 1
}

mkdir -p "$root"
jq -r '.layers[] | [.digest, .mediaType, .size] | @tsv' <<<"$m" | while IFS=$'\t' read -r digest type size; do
  case $type in *zstd) unpack="zstd -dc" ;; *gzip) unpack="gzip -dc" ;; *) unpack=cat ;; esac
  for try in 1 2 3; do
    sums=$(mktemp)
    if blob "$digest" "$size" \
        | tee >(sha256sum | cut -d' ' -f1 > "$sums") | $unpack \
        | tar -x -C "$root" --numeric-owner -p --exclude='*.debug' --exclude='dev/*'; then
      for _ in $(seq 20); do [ -s "$sums" ] && break; sleep 0.5; done
      [ "sha256:$(cat "$sums")" = "$digest" ] && break
    fi
    [ "$try" = 3 ] && { echo "layer $digest failed three times" >&2; exit 1; }
    echo "retrying $digest"
  done
  # Files that this layer deletes from the ones below it.
  find "$root" -xdev -name '.wh.*' ! -name '.wh..wh.*' -print0 | while IFS= read -r -d '' w; do
    rm -rf "$(dirname "$w")/$(basename "$w" | sed 's/^\.wh\.//')" "$w"
  done
  echo "unpacked $((size / 1000000)) MB, $(df -h --output=avail "$root" | tail -1 | tr -d ' ') free"
done
