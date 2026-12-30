#!/usr/bin/env bash
set -euo pipefail

repo=$(cd "$(dirname "$0")" && pwd)
workspace=${1:-"$repo/../dactyl-west"}
unset ZEPHYR_BASE
mkdir -p "$workspace"
cd "$workspace"
if [[ -d .west ]] && ! cmp -s "$repo/config/west.yml" config/west.yml; then
    echo "Manifest changed. Use a fresh workspace." >&2
    exit 1
fi
if [[ "$PWD" -ef "$repo" || config -ef "$repo" || ( -e config && ! -d .west ) ]]; then
    echo "Use a dedicated west workspace." >&2
    exit 1
fi
rm -rf config
cp -R "$repo/config" .
if [[ ! -d .west ]]; then
    west init -l config
fi
if [[ ! -f .west/update-complete ]]; then
    west update
    touch .west/update-complete
fi

export Zephyr_DIR="$PWD/zephyr/share/zephyr-package/cmake"
for shield in dactyl_manuform_5x6_left dactyl_manuform_5x6_right settings_reset; do
    west build -p always -s zmk/app -d "$shield" -b nrfmicro@1.3.0/nrf52840/zmk -- \
        -DSHIELD="$shield" -DZMK_CONFIG="$PWD/config" -DZMK_EXTRA_MODULES="$repo"
    cp "$shield/zephyr/zmk.uf2" "$shield.uf2"
done
