#!/bin/bash
set -eo pipefail
cd "$(dirname "$0")/.."
source tools/egl-env.sh
build/check build/"$1".mpk "${2:-0}" "${3:--1}" "${4:-0.23}" "${5:--0.05}" "${6:-1}" "${7:-1}" | ffmpeg -v error -y -f rawvideo -pix_fmt rgba -s "${SIZE:-540x1080}" -i - -frames:v 1 build/"$1".png
