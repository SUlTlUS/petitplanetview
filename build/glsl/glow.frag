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



layout(set=0,binding=2) uniform sampler2D src;


layout(location=0) in vec2 xy;
layout(location=0) out vec4 outColor;
vec3 emission(vec2 p){
    vec4 t=texture(src,p);
    if(!(item.flags.w!=0))return t.rgb;
    float weight=max(0.,1.-abs(t.a-.5)*2.45);
    return t.rgb*t.rgb*weight;
}
void main(){
    vec3 c=vec3(0.);
    float sum=0.;
    for(int i=-6;i<=6;i++){
        float w=exp(-.088*float(i*i));
        c+=emission(xy+item.params.yz*float(i))*w;
        sum+=w;
    }
    outColor=vec4(c/sum,1.);
}
