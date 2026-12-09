# shellcheck shell=bash
# fetch <name> <url> [sha256]
# Downloads the archive once into build/src and extracts it to build/src/<name>.
# Prints the extracted directory.
fetch() {
  local name="$1" url="$2" sum="${3:-}"
  local archive="$SRC_DIR/$name.archive"
  local dest="$SRC_DIR/$name"
  if [[ ! -f "$archive" ]]; then
    curl -fL --retry 3 --retry-delay 5 -o "$archive.part" "$url" >&2
    mv "$archive.part" "$archive"
  fi
  if [[ -n "$sum" ]]; then
    echo "$sum  $archive" | sha256sum -c - >&2
  else
    echo "note: no checksum pinned for $name ($(sha256sum "$archive" | cut -d' ' -f1))" >&2
  fi
  if [[ ! -d "$dest" ]]; then
    mkdir -p "$dest.tmp"
    tar -xf "$archive" -C "$dest.tmp" --strip-components=1
    mv "$dest.tmp" "$dest"
  fi
  printf '%s' "$dest"
}

# fetch_git <name> <url> <ref>
# Shallow clone with submodules (for projects whose plain archives lack submodules).
# Prints the checkout directory. The exact commit is logged so it can be pinned.
fetch_git() {
  local name="$1" url="$2" ref="$3"
  local dest="$SRC_DIR/$name"
  # Re-clone when the requested ref changed (the cached checkout may be another version).
  if [[ -d "$dest/.git" && "$(cat "$dest/.fetch-ref" 2>/dev/null)" != "$ref" ]]; then
    rm -rf "$dest"
  fi
  if [[ ! -d "$dest/.git" ]]; then
    rm -rf "$dest"
    if [[ "$ref" =~ ^[0-9a-f]{40}$ ]]; then
      git init -q "$dest" >&2
      git -C "$dest" fetch -q --depth 1 "$url" "$ref" >&2
      git -C "$dest" checkout -q FETCH_HEAD >&2
      git -C "$dest" submodule update -q --init --recursive --depth 1 >&2
    else
      git clone --depth 1 --branch "$ref" --recurse-submodules --shallow-submodules "$url" "$dest" >&2
    fi
    printf '%s' "$ref" > "$dest/.fetch-ref"
  fi
  echo "note: $name at $(git -C "$dest" rev-parse HEAD) ($ref)" >&2
  printf '%s' "$dest"
}
