#!/bin/sh

set -eu

if [ -t 1 ] && [ -z "${NO_COLOR:-}" ]; then
    brand='\033[38;5;118m'
    healthy='\033[38;5;48m'
    muted='\033[38;5;245m'
    reset='\033[0m'
else
    brand=''
    healthy=''
    muted=''
    reset=''
fi

read_build_metadata()
{
    project_version=$(sed -n '1{s/^[[:space:]]*//;s/[[:space:]]*$//;p;}' version.txt)
    build_number=$(git rev-list --count HEAD 2>/dev/null || printf '0')
    firmware_version="${project_version}+${build_number}"
    if git diff --quiet --ignore-submodules -- 2>/dev/null &&
       git diff --cached --quiet --ignore-submodules -- 2>/dev/null &&
       [ -z "$(git ls-files --others --exclude-standard 2>/dev/null)" ]; then
        source_state=clean
    else
        source_state=modified
    fi
}

rule()
{
    printf '%b%s%b\n' "$muted" \
        '────────────────────────────────────────────────────────' "$reset"
}

header()
{
    read_build_metadata
    if [ -f sdkconfig ] &&
       grep -q '^CONFIG_EASYIOT_PANEL_VERBOSE_DIAGNOSTICS=y$' sdkconfig; then
        diagnostics_mode='verbose redacted tracing'
    else
        diagnostics_mode='safe (verbose off)'
    fi
    printf '\n'
    rule
    printf '%bONOFRE  EASYIOT PANEL%b\n' "$brand" "$reset"
    printf 'Firmware    v%s\n' "${firmware_version:-unknown}"
    printf 'Source      %s\n' "$source_state"
    printf 'Target      ESP32-S3 · SenseCAP Indicator D1S / D1L / D1Pro\n'
    printf 'Runtime     Local LAN · mDNS · HTTP Digest · SSE\n'
    printf 'Features    Manual endpoint · saved devices · truthful control\n'
    printf 'Capacity    8 device sessions · 9 controls per Wi-Fi profile\n'
    printf 'Storage     4 Wi-Fi networks · device login · 4 dashboard profiles\n'
    printf 'Provision   Touchscreen · temporary WPA2 phone portal\n'
    printf 'Clock       Optional NTP · persisted timezone\n'
    printf 'Display     Top button · persisted idle off\n'
    printf 'Sensors     EasyIot climate SSE · local RP2040/COBS\n'
    printf 'Diagnostics %s\n' "$diagnostics_mode"
    printf 'Updates     Signed panel OTA on two-slot layouts\n'
    printf 'Disabled    Cloud · RP2040 firmware changes\n'
    rule
}

stage()
{
    printf '\n%b%s%b  %s\n' "$brand" "${1:-TASK}" "$reset" "${2:-}"
}

success()
{
    printf '%bPASS%b  %s\n' "$healthy" "$reset" "${1:-Completed}"
}

firmware()
{
    image=${1:-build/easyiot_panel.bin}
    if [ ! -f "$image" ]; then
        printf 'Firmware image not found: %s\n' "$image" >&2
        exit 1
    fi
    read_build_metadata
    embedded_version=$(dd if="$image" bs=1 skip=48 count=32 2>/dev/null | \
        tr -d '\000')
    if [ "$embedded_version" != "$firmware_version" ]; then
        printf 'Firmware version mismatch: binary=%s source=%s\n' \
            "${embedded_version:-unknown}" "$firmware_version" >&2
        printf 'Run make build before reporting or flashing this image.\n' >&2
        exit 1
    fi
    bytes=$(wc -c < "$image" | tr -d ' ')
    capacity=$((4 * 1024 * 1024))
    free=$((capacity - bytes))
    used_percent=$(((bytes * 100 + capacity - 1) / capacity))
    free_percent=$((100 - used_percent))
    digest=$(shasum -a 256 "$image" | awk '{print $1}')
    build_date=$(stat -f '%Sm' -t '%Y-%m-%d' "$image")
    image_dir=$(cd "$(dirname "$image")" && pwd -P)
    image_path="${image_dir}/$(basename "$image")"
    printf '\n'
    rule
    printf '%bFIRMWARE BUILD VERIFIED%b\n' "$healthy" "$reset"
    printf 'Version     %s\n' "$firmware_version"
    printf 'Build date  %s\n' "$build_date"
    printf 'Source      %s\n' "$source_state"
    printf 'Image       %s\n' "$image_path"
    printf 'Size        %s bytes (0x%X)\n' "$bytes" "$bytes"
    printf 'Partition   %s%% used · %s%% free\n' "$used_percent" "$free_percent"
    printf 'Free bytes  %s\n' "$free"
    printf 'SHA-256     %s\n' "$digest"
    printf 'RP2040      unchanged\n'
    rule
}

device()
{
    action=${1:-DEVICE}
    model=${2:-Unknown}
    port=${3:-Not configured}
    stage "$action" "$model ESP32-S3"
    printf 'Port        %s\n' "$port"
    printf 'RP2040      protected (usbmodem ports rejected)\n'
}

command=${1:-}
shift || true
case "$command" in
    header) header ;;
    stage) stage "$@" ;;
    success) success "$@" ;;
    firmware) firmware "$@" ;;
    device) device "$@" ;;
    *)
        printf 'Usage: %s {header|stage|success|firmware|device} ...\n' "$0" >&2
        exit 2
        ;;
esac
