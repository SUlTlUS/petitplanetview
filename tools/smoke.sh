#!/usr/bin/env bash
# Run at the project root. Pass any PMX ZIP files as additional arguments.
set -euo pipefail
cd "$(dirname "$0")/.."
source tools/egl-env.sh
bash tools/check.sh
mkdir -p build/tests
javac -encoding UTF-8 -d build/tests tools/PackTest.java app/src/main/java/meadow/isle/Pack.java
java -cp build/tests meadow.isle.PackTest "$@" >build/tests/models.txt
models=(app/src/main/assets/{mugi,maple,tuan}.glb)
while IFS= read -r path; do models+=("$path"); done <build/tests/models.txt
SIZE=180x360 build/check --verify "${models[@]}"
