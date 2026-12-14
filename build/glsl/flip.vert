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


layout(location=0) out vec2 xy;
void main(){
    xy=vec2(float((gl_VertexIndex<<1)&2),float(gl_VertexIndex&2));
    gl_Position=vec4(xy*2.-1.,.99999,1.);
    gl_Position.y=-gl_Position.y;
}
