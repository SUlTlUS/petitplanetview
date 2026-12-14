#!/usr/bin/env bash
# Render the same GLSL and animation code as the app at a fixed 24 Hz.
set -euo pipefail
cd "$(dirname "$0")/.."
source tools/egl-env.sh
export DEMO=1 SIZE=${SIZE:-720x1440} LP_NUM_THREADS=2
[[ $# == 4 ]] || { echo "Usage: bash tools/demo.sh first.mpk second.mpk third.mpk fourth.mpk" >&2; exit 2; }
for model in "$@"; do [[ -r "$model" ]] || { echo "Can't read $model" >&2; exit 2; }; done
renderer="${RENDERER:-build/check}"
render() {
    PLACE=0 "$renderer" "$1" 0 1 0 -.18 1 1 1 96 || return 1
    PLACE=4 "$renderer" "$3" 0 6 0 -.15 1.04 1 1 144 || return 1
    PLACE=1 "$renderer" "$2" 2 2 0 .0 1 1 1 96 || return 1
    PLACE=0 "$renderer" "$3" 1 3 0 -.04 1.01 1 1 96 || return 1
    PLACE=2 "$renderer" "$4" 0 4 0 -.18 1.124 1 1 144 || return 1
    PLACE=3 "$renderer" "$1" 2 5 0 -.16 1 1 1 96 || return 1
}
output="build/Meadow-demo.mp4"
render "$@" | ffmpeg -v error -y -f rawvideo -pix_fmt rgba -s "$SIZE" -r 24 -i - \
    -pix_fmt yuv420p -c:v libx264 -threads 2 -crf 17 -preset veryfast -movflags +faststart build/render.tmp.mp4
[[ $(ffprobe -v error -show_entries stream=nb_frames -of csv=p=0 build/render.tmp.mp4) == 672 ]]
mv build/render.tmp.mp4 "$output"
ffprobe -v error -show_entries stream=nb_frames,width,height,duration "$output"
