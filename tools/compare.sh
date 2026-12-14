#!/usr/bin/env bash
# Build both host renderers first. A Vulkan ICD is required for this test.
set -euo pipefail
cd "$(dirname "$0")/.."
source tools/egl-env.sh
models=(app/src/main/assets/{mugi,maple,tuan}.glb "$@")
build/check --sequence "${models[@]}" >build/opengl.rgba
build/vkcheck --sequence "${models[@]}" >build/vulkan.rgba
python3 - "${#models[@]}" <<'PY'
import numpy as np
import sys
def frames(api):
    data=np.fromfile('build/'+api+'.rgba','uint8')
    assert data.size==int(sys.argv[1])*15*180*360*4,(api,data.size)
    return data.reshape(-1,180*360,4)[:,:,:3]
a=frames('opengl')
b=frames('vulkan')
assert a.std((1,2)).min()>14 and b.std((1,2)).min()>14, 'blank frame'
error=np.abs(a.astype('int16')-b)
diff=error.mean((1,2))
print('OpenGL ES / Vulkan comparison on',len(diff),'frames. Average RGB error %.4f of 255, max frame average %.4f'%(diff.mean(),diff.max()))
assert diff.max()<4 and (error>42).mean()<.018, 'different images'
PY
