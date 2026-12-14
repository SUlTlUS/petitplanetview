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




layout(location=0) in vec2 xy;
layout(set=0,binding=2) uniform sampler2D scene;
layout(set=0,binding=3) uniform sampler2D zBuffer;
layout(set=0,binding=4) uniform sampler2D glowTex;




layout(location=0) out vec4 outColor;
float distanceAt(vec2 q){
    return 11.25/(75.-texture(zBuffer,q).r*74.85);
}
void main(){
    vec4 c=texture(scene,xy);
    vec3 color=c.rgb;
    float dist=distanceAt(xy);
    vec2 line=frame.screenSize.xy*clamp(.00108/frame.screenSize.xy.y,.73,1.93);
    vec2 dx=vec2(line.x,0.),dy=vec2(0.,line.y);
    vec4 l=texture(scene,xy-dx),r=texture(scene,xy+dx);
    vec4 b=texture(scene,xy-dy),t=texture(scene,xy+dy);
    float high=max(max(l.a,r.a),max(b.a,t.a));
    if(c.a>.74 || high>.74){
        float farthest=max(max(distanceAt(xy-dx),distanceAt(xy+dx)),max(distanceAt(xy-dy),distanceAt(xy+dy)));
        float edge=smoothstep(.124,.294,farthest-dist);
        float outside=step(.75,high)*(1.-smoothstep(.61,.99,c.a));
        color=mix(color,(l.rgb+r.rgb+b.rgb+t.rgb)*.25,.20);
        vec3 ink=color*vec3(.38,.326,.38)+vec3(.069,.028,.038);
        float silhouette=1.-smoothstep(.5,.993,min(min(l.a,r.a),min(b.a,t.a)));
        if((frame.options.x>0.)){
            color=mix(color,ink,edge*.66*(1.-outside));
            color=mix(color,vec3(.193,.126,.171),outside*.375);
        }
        if(int(frame.state.z)==2)color+=silhouette*vec3(.174,.232,.263)*(1.-outside);
    }else if(!(frame.options.y>0.)){
        float blur=dist>60.?1.16:clamp(abs(dist-14.)*.46-.33,.0,2.44);
        vec3 sum=vec3(0.);float weights=0.;
        for(int i=0;i<8;i++){
            float a=float(i)*2.39996;
            vec2 dir=vec2(cos(a),sin(a))*sqrt((float(i)+.5)/8.);
            vec4 v=texture(scene,xy+dir*blur*line);
            float w=1.-smoothstep(.535,.82,v.a);
            sum+=w*v.rgb;weights+=w;

        }
        color=(sum+color)/(1.+weights);
        if((int(frame.state.z)!=0||int(frame.state.w)!=0)&&int(frame.state.w)!=2){
            color+=texture(glowTex,xy).rgb*(int(frame.state.w)==3?vec3(.38,.309,.25):vec3(.53,.457,.38));
        }
    }
    vec2 q=xy-.5;
    color*=1.019-.138*dot(q,q);
    color+=(fract(52.982*fract(dot(gl_FragCoord.xy,vec2(.06711,.005837))))-.5)/255.;
    outColor=vec4(color,1.);
}
