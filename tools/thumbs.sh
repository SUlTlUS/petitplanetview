#!/bin/bash
set -eu -o pipefail
cd "$(dirname "$0")/.."
source tools/egl-env.sh
out=app/src/main/res/drawable-nodpi
mkdir -p "$out"
for place in 0 1 2 3 4; do
    samples=(garden bay studio moon farm)
    themes=(0 2 0 2 0)
    EMPTY=1 PLACE=$place SIZE=720x600 build/check app/src/main/assets/mugi.glb ${themes[place]} -1 1.3 0 1 1 |
        ffmpeg -loglevel error -f rawvideo -pix_fmt rgba -s 720x600 -i - -frames:v 1 -vf scale=288:240:flags=lanczos -y "$out/${samples[place]}.png"
done
# A small still of the chosen environment covers the first model upload.
# No imported character or file path is ever part of these images.
stills=app/src/main/assets/stills
mkdir -p "$stills"
for place in 0 1 2 3 4; do
    for light in 0 1 2; do
        EMPTY=1 PLACE=$place SIZE=360x720 build/check app/src/main/assets/mugi.glb "$light" -1 0 -.18 1 1 |
            ffmpeg -loglevel error -f rawvideo -pix_fmt rgba -s 360x720 -i - -frames:v 1 -q:v 4 -y "$stills/$place-$light.jpg"
    done
done
