#version 450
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




layout(location=3) in vec2 uv;

layout(set=0,binding=2) uniform sampler2D base;

void main(){
    if(((item.flags.w&2)!=0) && texture(base,uv).a<item.params.x)discard;
}
