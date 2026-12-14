#!/bin/bash
set -eu -o pipefail
cd "$(dirname "$0")/.."
source tools/egl-env.sh
build/check app/src/main/assets/"$1".glb "${@:2}" | ffmpeg -v error -y -f rawvideo -pix_fmt rgba -s "${SIZE:-540x1080}" -i - -frames:v 1 build/"$1".png
