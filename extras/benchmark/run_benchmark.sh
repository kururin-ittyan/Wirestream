#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
WIRE_SKETCH="$ROOT/extras/benchmark/WirePCA9685"
WIRESTREAM_SKETCH="$ROOT/extras/benchmark/WirestreamPCA9685"
BOARDS=(
  arduino:avr:uno
  arduino:avr:nano
  arduino:megaavr:nona4809
  rp2040:rp2040:rpipico
  esp32:esp32:esp32
  arduino:renesas_uno:minima
)

if ! command -v arduino-cli >/dev/null 2>&1; then
  echo "arduino-cli is required but was not found in PATH." >&2
  exit 1
fi

TMP_DIR="$(mktemp -d)"
trap 'rm -rf "$TMP_DIR"' EXIT

core_version() {
  local core="$1"
  arduino-cli core list | awk -v core="$core" '
    $1 == core { print $2; found = 1 }
    END { if (!found) exit 1 }
  '
}

measure() {
  local fqbn="$1"
  local sketch="$2"
  local label="$3"
  local log="$TMP_DIR/${label}.log"

  if ! arduino-cli compile --fqbn "$fqbn" --library "$ROOT" "$sketch" \
      >"$log" 2>&1; then
    cat "$log" >&2
    echo "Compilation failed: $label for $fqbn" >&2
    exit 1
  fi

  local flash ram
  flash="$(sed -nE 's/^Sketch uses ([0-9]+) bytes.*/\1/p' "$log" | tail -n 1)"
  ram="$(sed -nE 's/^Global variables use ([0-9]+) bytes.*/\1/p' "$log" | tail -n 1)"
  if [[ -z "$flash" || -z "$ram" ]]; then
    cat "$log" >&2
    echo "Could not parse Flash/RAM usage for $label on $fqbn" >&2
    exit 1
  fi
  printf '%s %s\n' "$flash" "$ram"
}

printf '| Board | Core | Wire Flash (B) | Wire RAM (B) | Wirestream Flash (B) | Wirestream RAM (B) | Flash Δ (B) | RAM Δ (B) |\n'
printf '| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |\n'

for fqbn in "${BOARDS[@]}"; do
  core="${fqbn%:*}"
  version="$(core_version "$core")" || {
    echo "Core $core is not installed. Install it with arduino-cli before running this script." >&2
    exit 1
  }
  wire_values="$(measure "$fqbn" "$WIRE_SKETCH" "wire-${fqbn//:/-}")"
  read -r wire_flash wire_ram <<<"$wire_values"
  stream_values="$(measure "$fqbn" "$WIRESTREAM_SKETCH" "wirestream-${fqbn//:/-}")"
  read -r stream_flash stream_ram <<<"$stream_values"
  printf '| `%s` | `%s@%s` | %s | %s | %s | %s | %+d | %+d |\n' \
    "$fqbn" "$core" "$version" "$wire_flash" "$wire_ram" \
    "$stream_flash" "$stream_ram" \
    "$((stream_flash - wire_flash))" "$((stream_ram - wire_ram))"
done
