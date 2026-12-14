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




layout(set=0,binding=3) uniform sampler2DShadow shadows;





float shadeAt(vec3 p,vec3 n){
    vec3 q=(frame.sunMatrix*vec4(p+n*.009,1.)).xyz*.5+.5;
    float edge=max(abs(q.x-.5),abs(q.y-.5));
    if(edge>=.499)return 1.;
    q.z-=.0008+.00075*(1.-abs(dot(n,frame.sunDirection.xyz)));
    float hit=texture(shadows,q);
    if(!(frame.options.y>0.)){
        vec2 d=vec2(.00062,.00112);
        hit+=texture(shadows,q+vec3(d,0.));
        hit+=texture(shadows,q-vec3(d,0.));
        hit+=texture(shadows,q+vec3(-d.y,d.x,0.));
        hit+=texture(shadows,q+vec3(d.y,-d.x,0.));
        hit*=.2;
    }
    return mix(hit,1.,smoothstep(.425,.498,edge));
}
float hash(vec2 p){
    vec3 q=fract(vec3(p.xyx)*vec3(.1031,.103,.0973));
    q+=dot(q,q.yzx+33.33);
    return fract((q.x+q.y)*q.z);
}
float noise(vec2 uv){
    vec2 p=floor(uv),f=fract(uv);f=f*f*(3.-2.*f);
    return mix(mix(hash(p),hash(p+vec2(1,0)),f.x),mix(hash(p+vec2(0,1)),hash(p+1.),f.x),f.y);
}

layout(location=0) in vec2 xy;



layout(set=0,binding=2) uniform sampler2D reflectedScene;
layout(location=0) out vec4 outColor;
float starField(vec2 uv){
    vec2 id=floor(uv),q=fract(uv)-.5;
    float a=hash(id);
    vec2 dp=abs(q-.65*(vec2(a,hash(id+8.2))-.5));
    float r=length(dp);
    float shine=1.-smoothstep(.006,.036+a*.044,r);
    if(a>.919)shine+=.73*(1.-smoothstep(.0,.019,dp.x*dp.y*6.+r*.055));
    return step(.675,a)*shine*(.67+.33*sin(14.1*a+frame.state.x*2.75));
}
float shootingStar(vec2 p,float seed){
    float t=frame.state.x*.268+seed;
    float cycle=floor(t);
    vec2 start=vec2(hash(vec2(cycle,seed))*.36-.24,.325);
    vec2 trail=normalize(vec2(.44+.27*hash(vec2(seed,cycle)),1.));
    vec2 q=p-start+vec2(-trail.x,trail.y)*fract(t)*.742;
    float w=abs(dot(q,trail.yx));
    float u=dot(q,vec2(-trail.x,trail.y));
    return (1.-smoothstep(.00021,.0015,w))*smoothstep(-.001,.0,u)*(1.-smoothstep(0.,.18,u))
        +.74*exp(-length(q)*155.);
}
vec3 skyColor(vec3 d){
    vec3 col=mix(frame.horizon.xyz,frame.zenith.xyz,smoothstep(-.046,.206,d.y));
    vec2 uv=d.xy/max(.25,-d.z);
    if(int(frame.state.w)==1 && int(frame.state.z)==2){
        col=mix(vec3(.267,.232,.64),vec3(.033,.054,.243),smoothstep(-.025,.16,d.y));
        float halo=length(uv-vec2(-.086,.075));
        col+=vec3(.58,.291,.051)*exp(-halo*19.5);
    }
    if(int(frame.state.w)==3 && int(frame.state.z)==2){
        float clouds=noise(uv*vec2(14.,29.)+frame.state.x*.017)+.38*noise(uv*vec2(27.,51.));
        float layers=floor(clouds*4.)/4.;
        col=mix(vec3(.107,.187,.441),vec3(.023,.054,.237),smoothstep(-.036,.146,d.y));
        col+=layers*vec3(.029,.031,.124);
        col+=vec3(.328,.216,.082)*exp(-length(uv-vec2(.064,.039))*11.5);
    }
    if(int(frame.state.z)==2){
        float stars=starField(uv*52.)+.56*starField(uv*103.+17.);
        stars+=shootingStar(uv,.031)+shootingStar(uv,.386)+shootingStar(uv,.717);
        col+=stars*vec3(1.,.89,.55);
        col+=.035*noise(uv*26.)*vec3(.21,.91,1.);
    }else{
        vec2 p=uv*vec2(4.72,10.8)+vec2(frame.state.x*.017,1.12);
        float n=noise(p*1.24)+.47*noise(p*2.46+11.)+.19*noise(p*4.71);
        float cloud=smoothstep(.956,1.015,n+.088*noise(p*9.24));
        vec3 base=int(frame.state.z)==1?vec3(1.,.79,.64):vec3(.84,.924,.978);
        col=mix(col,mix(base,vec3(1.,.989,.931),smoothstep(.94,1.21,n)),cloud*.895);
        float sun=length(uv-vec2(int(frame.state.w)==1?.109:-.088,int(frame.state.z)==1?.112:.227));
        col+=vec3(1.,.86,.54)*(.34*exp(-sun*14.)+.67*(1.-smoothstep(.021,.022,sun)));
    }
    return col;
}
vec3 meadow(vec3 p){
    vec2 q=p.xz;
    float coarse=noise(q*1.26),fine=noise(q*21.);
    float h=.16+.66*coarse+.14*fine+.055*hash(floor(q*68.));
    vec3 lawn=mix(vec3(.386,.653,.242),vec3(.838,.918,.395),h);
    float path=abs(q.x-.225*sin(q.y*1.35)-min(-q.y,0.)*.27)-.664+.19*(fine-.48);
    path=min(path,length(q*vec2(.88,1.16))-1.09+.11*(fine-.48));
    vec3 earth=mix(vec3(.872,.654,.341),vec3(1.,.891,.61),h);
    vec3 c=mix(earth,lawn,smoothstep(-.026,.092,path));
    if(int(frame.state.w)==4){
        // Cultivated strips flanking the path and a grassy boundary at the fence.
        vec2 fieldPos=abs(q-vec2(.0,.164));
        float distanceToField=max(max(.937-fieldPos.x,fieldPos.x-4.651),fieldPos.y-3.648);
        float groove=fract(fieldPos.x*1.182+.038*fine);
        float furrow=smoothstep(.013,.245,groove)*(1.-smoothstep(.8,.991,groove));
        vec3 soil=mix(vec3(.461,.229,.102),vec3(.881,.529,.223),.192+h*.49+furrow*.241);
        float pebble=smoothstep(.832,.907,noise(q*vec2(8.,14.)));
        vec3 trail=mix(vec3(.912,.682,.342),vec3(1.,.918,.534),h)*(.994-.093*pebble);
        c=mix(lawn,trail,1.-smoothstep(.798,.942,fieldPos.x+.099*(fine-.5)));
        c=mix(soil,c,smoothstep(-.073,.021,distanceToField+.062*(fine-.5)));
        c*=1.-.21*exp(-dot((q-vec2(-1.5,-.61))*1.74,(q-vec2(-1.5,-.61))*1.74));
        c*=1.-.19*exp(-dot((q-vec2(1.689,-1.122))*2.,(q-vec2(1.689,-1.122))*2.));
    }
    float visibility=shadeAt(p,vec3(0,1,0));
    float ao=exp(-dot(q,q)*1.73)*(.232-frame.state.y*.253);
    ao+=.202*(1.-smoothstep(.05,.65,length(q*vec2(1.,1.94))))*(1.-frame.state.y);
    c*=vec3(1.)-ao*vec3(1.13,1.024,.72);
    c*=mix(vec3(.648,.635,.67),vec3(1.),visibility)*frame.sunColor.xyz;
    if(int(frame.state.z)==2)c+=vec3(.052,.074,.052);
    if(int(frame.state.w)==4 && int(frame.state.z)==2)c+=vec3(.173,.079,.023)*exp(-.238*length(q+vec2(0,2.38)));
    return mix(c,frame.horizon.xyz,smoothstep(4.,27.,-p.z));
}
// The mirror pass projects the same skinned meshes across the water plane.
// Perturb its texture coordinates in world space so ripples stay on the lake
// during camera movement. Transparent black represents empty sky.
vec3 reflection(vec3 water,vec3 p,float h,float wake){
    if((frame.options.y>0.))return water;
    vec2 q=p.xz;
    float ripple=noise(q*vec2(3.49,11.)+vec2(-.72,.44)*frame.state.x);
    float swing=.0045+.012*smoothstep(1.,9.,abs(p.z));
    vec2 uv=xy+vec2((h-.5)*1.42,(ripple-.5)*1.1+(h-.5)*.84)*swing;
    vec4 mirrored=texture(reflectedScene,uv);
    float incidence=abs(normalize(frame.viewer.xyz-p).y);
    float amount=mix(.48,.17,smoothstep(.05,.47,incidence))*(1.-wake*.83);
    vec3 tint=int(frame.state.z)==2?vec3(.80,.93,1.):vec3(.82,.972,1.);
    return water*(1.-mirrored.a*amount)+mirrored.rgb*tint*amount;
}
vec3 sea(vec3 p){
    vec2 q=p.xz;
    vec2 wave=q*vec2(1.04,4.84);
    float h=.61*noise(wave+frame.state.x*vec2(.36,-.22))+.39*noise(wave*2.91-frame.state.x*vec2(.49,.61));
    float wake=smoothstep(.645,.751,h);
    float far=smoothstep(2.1,18.,-q.y);
    vec3 nearColor=int(frame.state.z)==2?vec3(.023,.202,.292):vec3(.056,.578,.691);
    vec3 farColor=int(frame.state.z)==2?vec3(.219,.293,.551):vec3(.474,.82,.883);
    vec3 water=mix(nearColor,farColor,far);
    water+=vec3(.028,.123,.142)*(h*1.874-.43)+wake*vec3(.133,.357,.36);
    if(int(frame.state.w)==3){
        vec3 green=vec3(.024,.306,.296);
        vec3 lake=vec3(.026,.123,.256);
        water=mix(lake,green,smoothstep(-1.71,2.77,-p.z));
        if(int(frame.state.z)==1)water=mix(water,vec3(.539,.266,.378),.681);
        if(int(frame.state.z)==0)water=mix(water,vec3(.124,.61,.696),.711);
        float x=q.x/max(1.,14.-p.z);
        water=reflection(water,p,h,wake);
        float reflected=1.-smoothstep(.024,.083,abs(x-.067+(h-.5)*.133));
        float glow=smoothstep(.52,.724,h)*reflected;
        water+=vec3(.114,.293,.214)*(.8*h+wake*1.078)+glow*vec3(.888,.678,.289);
        float dist=length(q*vec2(.513,1.007));
        float ripple=1.-smoothstep(.0,.07,abs(dist-.93-.167*(h-.5)));
        water+=vec3(.449,.867,.844)*(ripple*.91+exp(-abs(1.25-dist)*4.3)*wake);
        water+=vec3(.88,.542,.076)*exp(-2.26*length(q-vec2(-1.076,.636)))*h;
        float shadow=shadeAt(p,vec3(0,1,0));
        water*=.745+.255*shadow;
        return mix(water,int(frame.state.z)==2?vec3(.044,.143,.231):frame.horizon.xyz,smoothstep(12.,33.,-p.z));
    }
    float x=q.x/max(1.,14.-p.z);
    water=reflection(water,p,h,wake);
    float moon=1.-smoothstep(.0,.057,abs(x+.086+(h-.5)*.09));
    float ring=smoothstep(.57,.66,noise(vec2(length(q)*16.-frame.state.x,atan(q.x,q.y)*6.)));
    water+=vec3(.99,.657,.218)*moon*smoothstep(.34,.76,h)*.96;
    water+=vec3(.318,.631,.694)*ring*exp(-abs(length(q)-2.226)*3.74);
    water*=mix(vec3(1.),frame.sunColor.xyz,.44)*(.68+.32*shadeAt(p,vec3(0,1,0)));
    if(int(frame.state.z)==1)water=mix(water,vec3(.625,.448,.69)*(.412+h),.669);
    return mix(water,frame.horizon.xyz,smoothstep(10.,32.,-p.z)*.65);
}
vec3 studio(vec3 d){
    vec3 dark=int(frame.state.z)==0?vec3(.468,.786,.769):(int(frame.state.z)==1?vec3(.912,.574,.454):vec3(.133,.163,.298));
    vec3 light=int(frame.state.z)==0?vec3(.892,.971,.867):(int(frame.state.z)==1?vec3(1.,.897,.731):vec3(.41,.434,.604));
    vec3 c=mix(dark,light,1.-smoothstep(.0,.654,length((xy-vec2(.5,.484))*vec2(.77,1.))));
    if(d.y<-.001){
        vec3 p=frame.viewer.xyz-d*(frame.viewer.xyz.y/d.y);
        float ao=.184*exp(-dot(p.xz,p.xz)*1.68)*(1.-frame.state.y);
        float shadow=(1.-shadeAt(p,vec3(0,1,0)))*.179;
        c*=1.-shadow-ao;
    }
    return c;
}
void main(){
    vec4 a=frame.inverseCamera*vec4(xy*2.-1.,1.,1.);
    vec3 d=normalize(a.xyz/a.w-frame.viewer.xyz);
    vec3 c;
    gl_FragDepth=1.;
    float seaLevel=int(frame.state.w)==1?.255:(int(frame.state.w)==3?.431:0.);
    if(int(frame.state.w)==2)c=studio(d);
    else if(d.y<-(frame.viewer.xyz.y+seaLevel)/68.){
        vec3 p=frame.viewer.xyz-d*((frame.viewer.xyz.y+seaLevel)/d.y);
        vec4 clip=((item.flags.w&4)!=0?frame.sunMatrix:frame.camera)*vec4(p,1.);
        gl_FragDepth=clamp(.5+.5*clip.z/clip.w,0.,1.);
        c=(int(frame.state.w)==0||int(frame.state.w)==4)?meadow(p):sea(p);
        if(-p.z>34.)c=mix(c,skyColor(d),smoothstep(34.,50.,-p.z));
    }else c=skyColor(d);
    outColor=vec4(c,0.);
}
