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
layout(set=0,binding=1,std430) readonly buffer Transforms { mat4 bones[]; } palette;


layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNormal;
layout(location=2) in vec4 aColor;
layout(location=3) in vec2 aUv;
layout(location=4) in vec4 aJoint;
layout(location=5) in vec4 aWeight;
layout(location=6) in vec3 blinkDelta;
layout(location=7) in vec3 smileDelta;
layout(location=8) in vec3 mouthDelta;


mat4 bone(int i){return palette.bones[item.flags.z+i];}





layout(location=0) out vec3 normal;
layout(location=1) out vec3 pos;
layout(location=2) out vec4 tint;
layout(location=3) out vec2 uv;
void main(){
    mat4 m=item.objectMatrix;
    vec3 vertex=aPos;
    if((item.flags.z>=0)){
        ivec4 j=ivec4(aJoint);
        mat4 blend=aWeight.x*bone(j.x);
        if(aWeight.y!=0.)blend+=aWeight.y*bone(j.y);
        if(aWeight.z!=0.)blend+=aWeight.z*bone(j.z);
        if(aWeight.w!=0.)blend+=aWeight.w*bone(j.w);
        vertex+=blinkDelta*frame.face.xyz.x+smileDelta*frame.face.xyz.y+mouthDelta*frame.face.xyz.z;
        m=m*blend;
    }
    pos=(m*vec4(vertex,1)).xyz;
    if(item.flags.x==1)pos.x+=pos.y*pos.y*.19*sin(frame.state.x*2.+pos.z+pos.x*3.);
    if(item.flags.x==2)pos.x+=pos.y*.006*sin(frame.state.x*1.4+pos.z+pos.x*3.);
    if(item.flags.x==11){
        // Keep the base of the stalk anchored and let the flower bend as a unit.
        pos.x+=.019*pos.y*pos.y*sin(1.915*frame.state.x+.68*pos.x+.49*pos.z);
        pos.z+=.011*pos.y*sin(1.54*frame.state.x+.71*pos.x);
    }
    if(item.flags.x==6){
        pos.y+=.047*sin(frame.state.x*1.7+pos.x*2.+pos.z)+.026*sin(frame.state.x*2.7+pos.z*3.);
        pos.x+=.013*cos(frame.state.x*1.4+pos.z);
    }
    normal=mat3(m)*aNormal;
    tint=aColor;
    uv=aUv;
    vec3 projected=pos;
    if(item.params.w<0.)projected.y=2.*item.params.w-pos.y;
    gl_Position=((item.flags.w&4)!=0?frame.sunMatrix:frame.camera)*vec4(projected,1);
    gl_Position.z=(gl_Position.z+gl_Position.w)*.5;
}
