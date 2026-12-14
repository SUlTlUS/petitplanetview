#!/bin/bash
set -e
MESA_DEBUG=1 bash tools/frame.sh 2 0 -1 .27 -.32
bash tools/frame.sh 3 2 -1 .1 .3 1 0
bash tools/frame.sh 1 1 -1 .6 .15
bash tools/frame.sh 0 0 1 .64 -.18 1 0
montage build/{0,1,2,3}.png -tile 4x1 -geometry 365x730+1+1 build/play.png
