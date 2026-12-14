"""Compile the Android Vulkan shaders from the same source as OpenGL ES.
The geometry pass uses GL-style framebuffer rows offscreen. Only the final
presentation is flipped. Vulkan depth clips in [0,w] instead of [-w,w].
"""
import re
import os
import subprocess
from pathlib import Path

root = Path(__file__).resolve().parents[1]
src = (root/'app/src/main/cpp/shaders.hpp').read_text()
glsl = dict(re.findall(r'const char\s*\*\s*(\w+)\s*=\s*R"\((.*?)\)";', src, re.S))
gen = root/'build'/'glsl'
out = root/'app/src/main/assets/vk'
gen.mkdir(exist_ok=True, parents=True)
out.mkdir(exist_ok=True, parents=True)
tools = Path(os.environ.get('NDK', '/usr'))/'shader-tools'/'linux-x86_64'
def tool(name):
    return str(tools/name) if (tools/name).is_file() else name

layout = """#version 450
layout(set=0,binding=0,std140) uniform Frame {
    mat4 camera, sunMatrix, inverseCamera, ship;
    vec4 sunDirection, sunColor, horizon, zenith, viewer;
    vec4 state, options, screenSize, face;
} frame;
layout(push_constant) uniform Item {
    mat4 objectMatrix;
    vec4 diffuse;
    ivec4 flags;
    vec4 params;
} item;
"""
samplers={'base':2, 'src':2, 'scene':2, 'reflectedScene':2, 'shadows':3, 'zBuffer':3, 'glowTex':4}
locations={'normal':0,'pos':1,'tint':2,'uv':3,'xy':0,'outColor':0,
           'glow':0,'pet':1,'quadUV':2}
params={
 'VP':'((item.flags.w&4)!=0?frame.sunMatrix:frame.camera)',
 'inv':'frame.inverseCamera', 'sunVP':'frame.sunMatrix',
 'model':'item.objectMatrix','diffuseColor':'item.diffuse',
 'lightDir':'frame.sunDirection.xyz','lightColor':'frame.sunColor.xyz',
 'haze':'frame.horizon.xyz','top':'frame.zenith.xyz','eye':'frame.viewer.xyz',
 'time':'frame.state.x','jump':'frame.state.y','theme':'int(frame.state.z)',
 'place':'int(frame.state.w)','inkOn':'(frame.options.x>0.)','economy':'(frame.options.y>0.)',
 'ratio':'frame.options.z','affection':'frame.options.w','pixel':'frame.screenSize.xy',
 'expression':'frame.face.xyz','prop':'item.flags.x','kind':'item.flags.y','skin':'(item.flags.z>=0)',
 'hero':'((item.flags.w&1)!=0)','textured':'((item.flags.w&2)!=0)',
 'mask':'(item.flags.w!=0)','cut':'item.params.x','stepUV':'item.params.yz',
 'mirrorHeight':'item.params.w'
}
def interface(m):
    qualifier, side, typ, names = m.groups()
    return '\n'.join(f'layout(location={locations[name.strip()]}) {qualifier or ""}{side} {typ} {name.strip()};' for name in names.split(','))

def build(name, body):
    src=re.sub(r'^#version[^\n]*|^precision [^;]*;', '', body, flags=re.M)
    header=layout
    if name=='model.vert':
        src=src.replace('uniform mat4 bones[56];','')
        src=src.replace('return bones[i];','return palette.bones[item.flags.z+i];')
        header+='layout(set=0,binding=1,std430) readonly buffer Transforms { mat4 bones[]; } palette;\n'
        src=src.rstrip()[:-1]+'    gl_Position.z=(gl_Position.z+gl_Position.w)*.5;\n}'
    if name=='flip.vert':
        src=src.rstrip()[:-1]+'    gl_Position.y=-gl_Position.y;\n}'
    if name=='motes.vert':
        # Full-size particles without requiring the optional largePoints feature.
        src=src.replace('void main(){','out vec2 quadUV;\nfloat pointWidth;\nvoid centerPoint(){')
        src=src.replace('gl_VertexID','gl_InstanceIndex').replace('gl_PointSize','pointWidth')
        src+="""
void main(){
    centerPoint();
    int i=gl_VertexIndex;
    quadUV=vec2(float(i==1||i==4||i==5),float(i==2||i==3||i==5));
    gl_Position.y=-gl_Position.y;
    gl_Position.z=.5*gl_Position.w;
    gl_Position.xy+=(quadUV*2.-1.)*pointWidth*gl_Position.w/frame.screenSize.zw;
}"""
    if name=='sparkle.frag':
        src='in vec2 quadUV;\n'+src.replace('gl_PointCoord','quadUV')
    src=src.replace('gl_VertexID','gl_VertexIndex')
    def uniform(m):
        typ, names=m.groups()
        if typ.startswith('sampler'):
            return f'layout(set=0,binding={samplers[names]}) uniform {typ} {names};'
        for field in names.split(','):
            assert field.strip() in params,(name,field)
        return ''
    src=re.sub(r'uniform\s+(?:highp\s+)?(\w+)\s+([^;]+);', uniform, src)
    src=re.sub(r'^(flat )?(in|out)\s+(?:highp\s+)?(\w+)\s+([\w, ]+);', interface, src, flags=re.M)
    for before,after in params.items():
        if before=='VP' and name=='motes.vert':after='(frame.camera*frame.ship)'
        src=re.sub(r'\b'+before+r'\b',after,src)
    file=gen/name
    file.write_text(header+'\n'+src+'\n')
    binary=out/(name+'.spv')
    subprocess.run([tool('glslc'),'--target-env=vulkan1.0','-O',str(file),'-o',str(binary)],check=True)
    subprocess.run([tool('spirv-val'),'--target-env','vulkan1.0',str(binary)],check=True)
    print(name,binary.stat().st_size)
for name,keys in {
    'model.vert':['vert'],'model.frag':['common','frag'],'depth.frag':['depthPass'],
    'screen.vert':['screen'],'flip.vert':['screen'],'sky.frag':['common','sky'],
    'glow.frag':['glowPass'],'finish.frag':['finish'],'motes.vert':['motes'],'sparkle.frag':['sparkle']
}.items():
    build(name,''.join(glsl[k] for k in keys))
