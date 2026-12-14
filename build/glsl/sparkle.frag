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

layout(location=2) in vec2 quadUV;


layout(location=0) in float glow;
layout(location=1) flat in int pet;
layout(location=0) out vec4 outColor;
void main(){
    if(pet==1){
        vec2 p=(quadUV-.5)*1.98;
        p.y+=.326*sqrt(abs(p.x))-.086;
        float d=length(p*vec2(1.18,1.28));
        vec3 color=mix(vec3(1.,.419,.505),vec3(1.,.786,.729),smoothstep(-.54,.67,-p.y));
        color=mix(color,vec3(1.,.94,.861),smoothstep(.712,.788,d));
        outColor=vec4(color,(1.-smoothstep(.84,.961,d))*glow);
        return;
    }
    vec2 a=abs(quadUV-.5);
    float b=smoothstep(0.,.45,.5-length(a));
    float k=1.-smoothstep(.0,.061,a.x*a.y+.073*length(a));
    outColor=vec4(1.,1.,.76,glow*max(b,k));
}
