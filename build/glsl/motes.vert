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




layout(location=0) out float glow;
layout(location=1) flat out int pet;
layout(location=2) out vec2 quadUV;
float pointWidth;
void centerPoint(){
    pet=gl_InstanceIndex>=46?1:0;
    if(pet==1){
        float i=float(gl_InstanceIndex-46);
        float t=clamp((frame.options.w-.187*i)/.998,0.,1.);
        glow=smoothstep(0.,.164,t)*(1.-smoothstep(.598,1.,t));
        float side=(mod(i,2.)-.5)*2.;
        vec3 anchor=vec3(side*(.856+.221*t+.074*sin(6.28*t+i)),2.69+.73*t+.11*i,.641);
        gl_Position=(frame.camera*frame.ship)*vec4(anchor,1.);
        pointWidth=frame.options.z*(.57+.432*glow)*(33.-2.68*i);
        return;
    }
    float i=float(gl_InstanceIndex);
    float x=fract(sin(i*46.3)*471.73+frame.state.x*.017);
    float y=fract(cos(i*78.)*876.32+frame.state.x*.042+.035*sin(17.*x+i));
    gl_Position=vec4(x*2.-1.,y*1.45-.95,0.,1.);
    glow=.73*pow(.5+.5*sin(frame.state.x*1.96+i*25.3),2.);
    pointWidth=frame.options.z*(4.+mod(i,9.));
}
void main(){
    centerPoint();
    int i=gl_VertexIndex;
    quadUV=vec2(float(i==1||i==4||i==5),float(i==2||i==3||i==5));
    gl_Position.y=-gl_Position.y;
    gl_Position.z=.5*gl_Position.w;
    gl_Position.xy+=(quadUV*2.-1.)*pointWidth*gl_Position.w/frame.screenSize.zw;
}
