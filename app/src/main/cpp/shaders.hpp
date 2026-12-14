#pragma once
static const char *vert=R"(#version 300 es
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNormal;
layout(location=2) in vec4 aColor;
layout(location=3) in vec2 aUv;
layout(location=4) in vec4 aJoint;
layout(location=5) in vec4 aWeight;
layout(location=6) in vec3 blinkDelta;
layout(location=7) in vec3 smileDelta;
layout(location=8) in vec3 mouthDelta;
uniform vec3 expression;
uniform mat4 bones[56];
mat4 bone(int i){return bones[i];}
uniform mat4 VP,model;
uniform bool skin;
uniform int prop;
uniform float time;
uniform float mirrorHeight;
out vec3 normal,pos;
out vec4 tint;
out vec2 uv;
void main(){
    mat4 m=model;
    vec3 vertex=aPos;
    if(skin){
        ivec4 j=ivec4(aJoint);
        mat4 blend=aWeight.x*bone(j.x);
        if(aWeight.y!=0.)blend+=aWeight.y*bone(j.y);
        if(aWeight.z!=0.)blend+=aWeight.z*bone(j.z);
        if(aWeight.w!=0.)blend+=aWeight.w*bone(j.w);
        vertex+=blinkDelta*expression.x+smileDelta*expression.y+mouthDelta*expression.z;
        m=m*blend;
    }
    pos=(m*vec4(vertex,1)).xyz;
    if(prop==1)pos.x+=pos.y*pos.y*.19*sin(time*2.+pos.z+pos.x*3.);
    if(prop==2)pos.x+=pos.y*.006*sin(time*1.4+pos.z+pos.x*3.);
    if(prop==11){
        // Keep the base of the stalk anchored and let the flower bend as a unit.
        pos.x+=.019*pos.y*pos.y*sin(1.915*time+.68*pos.x+.49*pos.z);
        pos.z+=.011*pos.y*sin(1.54*time+.71*pos.x);
    }
    if(prop==6){
        pos.y+=.047*sin(time*1.7+pos.x*2.+pos.z)+.026*sin(time*2.7+pos.z*3.);
        pos.x+=.013*cos(time*1.4+pos.z);
    }
    normal=mat3(m)*aNormal;
    tint=aColor;
    uv=aUv;
    vec3 projected=pos;
    if(mirrorHeight<0.)projected.y=2.*mirrorHeight-pos.y;
    gl_Position=VP*vec4(projected,1);
})";
static const char *depthPass=R"(#version 300 es
precision highp float;
precision highp int;
in vec2 uv;
uniform bool textured;
uniform sampler2D base;
uniform float cut;
void main(){
    if(textured && texture(base,uv).a<cut)discard;
})";
static const char* common=R"(#version 300 es
precision highp float;
precision highp int;
uniform highp sampler2DShadow shadows;
uniform mat4 sunVP;
uniform vec3 lightColor,haze,lightDir;
uniform float time;
uniform int theme,place;
uniform bool economy;
float shadeAt(vec3 p,vec3 n){
    vec3 q=(sunVP*vec4(p+n*.009,1.)).xyz*.5+.5;
    float edge=max(abs(q.x-.5),abs(q.y-.5));
    if(edge>=.499)return 1.;
    q.z-=.0008+.00075*(1.-abs(dot(n,lightDir)));
    float hit=texture(shadows,q);
    if(!economy){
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
)";
static const char *frag=R"(
in vec3 normal,pos;
in vec4 tint;
in vec2 uv;
uniform bool textured,hero;
uniform vec4 diffuseColor;
uniform int kind,prop;
uniform float cut;
uniform float mirrorHeight;
uniform sampler2D base;
uniform vec3 eye;
out vec4 outColor;
void main(){
    if(mirrorHeight<0. && pos.y<mirrorHeight)discard;
    vec4 c=tint*diffuseColor;
    if(textured)c*=texture(base,uv);
    if(c.a<cut)discard;
    vec3 n=normalize(normal);
    vec3 viewer=eye;
    if(mirrorHeight<0.)viewer.y=2.*mirrorHeight-viewer.y;
    vec3 view=normalize(viewer-pos);
    if(!hero && dot(n,view)<0.)n=-n;
    float ndl=dot(n,lightDir);
    float key=shadeAt(pos,n);
    float rim=1.-max(0.,dot(view,n));
    float up=clamp(n.y*.5+.5,0.,1.);
    float lit=smoothstep(-.16,.025,ndl);
    vec3 col;
    if(hero){
        // Two diffuse bands, a softer face terminator, protected eye highlights.
        float wrap=lit*.72+.28*smoothstep(-.06,.91,ndl);
        float sun=key*wrap;
        if(kind==1)sun=mix(.88,smoothstep(-.46,.4,ndl)*(.77+.23*key),.51);
        if(kind==2)sun=.96;
        vec3 ambient=mix(vec3(.638,.585,.644),vec3(.878,.839,.91),up);
        vec3 bright=vec3(1.055,1.013,.947);
        vec3 bounce=vec3(.072,.042,.02)*(1.-up);
        if(theme==1){
            ambient*=vec3(.936,.805,.94);bright*=vec3(1.08,.93,.815);
        }else if(theme==2){
            ambient*=vec3(.833,.898,.98);bright=vec3(.889,.91,1.01);
        }
        col=c.rgb*(mix(ambient,bright,sun)+bounce);
        // A narrow satin lobe on hair, a tighter highlight on small metal parts.
        float h=max(0.,dot(n,normalize(view+lightDir)));
        if(kind==4)col+=vec3(.50,.43,.26)*smoothstep(.926,.98,h)*key;
        if(kind==3)col+=c.rgb*.099*smoothstep(.79,.86,h)*key;
        float edge=smoothstep(.58,.93,rim)*smoothstep(-.3,.61,dot(n,vec3(-.68,.74,0.)));
        col+=edge*(theme==2?vec3(.43,.54,.68):vec3(.45,.36,.214));
        col*=mix(.73,1.,smoothstep(-.042,.168,pos.y));
        if(place==3){
            // Cool sky fill with soft backlight from the arch and a point lamp on the skiff.
            float lantern=exp(-length(pos-vec3(-1.087,.855,-.111))*1.41);
            col+=lantern*c.rgb*vec3(.381,.202,.058);
            float kick=smoothstep(.39,.89,rim)*smoothstep(-.14,.746,dot(n,vec3(.9,.52,0.)));
            col+=kick*vec3(.352,.27,.139);
            col+=.03*c.rgb*vec3(.81,.44,.34)*up;
        }
        if(place==4 && theme==2){
            col+=c.rgb*vec3(.185,.089,.032)*smoothstep(-.24,.92,n.z+.17*n.x);
        }
        col=col*.982+vec3(.012,.008,.017);
    }else{
        vec3 baseColor=c.rgb;
        if(theme==1 && (prop==2 || prop==1)){
            float leaf=smoothstep(.01,.13,c.g-c.r);
            baseColor=mix(baseColor,vec3(1.21*c.g,.768*c.g,.31*c.g),leaf*.89);
        }
        if(prop==4){
            baseColor+=vec3(.24,.185,.13)*smoothstep(.76,.84,noise(vec2(pos.x*13.,pos.y*3.+time*2.5)));
        }
        float diffuse=.70*lit+.30*smoothstep(0.,.88,ndl);
        float sun=diffuse*key;
        vec3 indirect=mix(vec3(.591,.57,.614),vec3(.836,.825,.866),up);
        col=baseColor*mix(indirect,vec3(1.068,1.036,.934),sun);
        col*=mix(.737,1.,smoothstep(-.03,.21,pos.y));
        col*=lightColor;
        if(theme==2)col+=vec3(.04,.125,.133)*up*rim;
        if(prop==3)col=theme==0?vec3(.95,.827,.55):vec3(1.,.848,.44);
        float fog=smoothstep(1.,14.,-pos.z)*.41+smoothstep(10.,39.,-pos.z)*.365;
        if(place==1)fog*=.68;
        col=mix(col,haze,fog);
        if(prop==5)col=baseColor*(.926+.174*max(0.,dot(n,vec3(-.5,.66,.56))))+vec3(.068,.062,.054);
        if(prop==6)col=baseColor*(1.09+.19*sin(time*2.+pos.x*4.+pos.z));
        if(prop==7){
            // Painted timbers and brass edge; keep the deck shadowed under the shoes.
            float spark=exp(-length(pos-vec3(-1.08,.85,-.13))*1.176);
            col=mix(col,c.rgb*.841,.36)+vec3(.448,.265,.081)*spark;
            col+=vec3(.247,.16,.045)*smoothstep(.69,.91,rim);
            col*=1.-.231*exp(-dot(pos.xz,pos.xz)*2.434);
            col=mix(vec3(.052,.287,.35),col,smoothstep(-.522,-.251,pos.y));
        }
        if(prop==8){
            // Tint.r is the distance across the inset edge. Tint.g runs along the crescent.
            float lip=tint.r;
            float mottle=noise(pos.xy*2.59)+.31*noise(pos.xy*6.1);
            float crater=smoothstep(.832,.96,mottle);
            vec3 cream=mix(vec3(1.,.693,.274),vec3(1.015,.951,.576),smoothstep(.1,5.6,pos.y));
            cream-=vec3(.018,.093,.072)*crater;
            cream+=vec3(.091,.082,.063)*smoothstep(.79,.97,lip);
            float flow=noise(vec2(lip*33.,tint.g*49.-time*1.17));
            float fleck=smoothstep(.689,.827,flow+.134*noise(vec2(lip*81.,tint.g*93.-time*1.71)));
            vec3 stream=mix(vec3(.241,.618,1.),vec3(.735,.993,1.),
                smoothstep(.003,.275,lip)+fleck*.526);
            stream+=.185*vec3(.743,.912,1.)*(1.-smoothstep(.0,.034,lip));
            col=mix(stream,cream,smoothstep(.122,.15,lip));
            col+=vec3(.08,.129,.109)*(1.-smoothstep(.153,.253,lip))*smoothstep(.075,.154,lip);
            col+=vec3(.091,.067,.038)*(1.-smoothstep(.0,.39,tint.b));
            if(theme==0)col=mix(col,vec3(.91,.982,1.),.31);
            if(theme==1)col*=vec3(1.,.927,.871);
        }
        if(prop==9){
            col=c.rgb*vec3(.82,.98,.992)+vec3(.041,.036,.083)*up;
            if(theme!=2)col=mix(col*1.16,haze,.49);
        }
        if(prop==10){
            float sheen=dot(n,normalize(view+lightDir+vec3(.0,.16,.0)));
            float wax=smoothstep(.093,.34,c.r-c.g);
            col+=wax*vec3(.184,.128,.054)*smoothstep(.902,.934,sheen)*key;
            col+=wax*vec3(.089,.079,.035)*smoothstep(.968,.979,sheen)*key;
            col+=vec3(.046,.012,.0)*wax*rim;
        }
        if(prop==11)col+=vec3(.131,.102,.009)*max(0.,c.r-c.b)*smoothstep(-.181,.396,ndl);
        if(place==4 && theme==2 && prop!=3){
            // Warm pools beneath the festoon lights spill onto the vegetables.
            vec3 lightDelta=vec3(abs(pos.x)-1.62,pos.y-2.11,pos.z+2.38);
            float glowFalloff=1./(1.+.264*dot(lightDelta,lightDelta));
            col+=baseColor*vec3(.674,.342,.085)*glowFalloff*(.71+.29*up);
            col+=vec3(.046,.086,.107)*smoothstep(.396,.921,rim)*up;
        }
        if(place==1 && prop==0){
            float lamp=length(abs(pos.xz)-vec2(1.554,1.013));
            col+=vec3(.33,.196,.064)*exp(-lamp*1.631);
            if(abs(pos.y)<.022)col*=1.-.25*exp(-dot(pos.xz,pos.xz)*1.65);
        }
        if(prop==12)col=baseColor*(.858+.245*rim+.147*key);
    }
    outColor=vec4(col,(mirrorHeight<0.||hero)?1.:((prop==3 || prop==5 || prop==6 || prop==12)?.5:(prop==8?.19:0.)));
})";
static const char *screen=R"(#version 300 es
out vec2 xy;
void main(){
    xy=vec2(float((gl_VertexID<<1)&2),float(gl_VertexID&2));
    gl_Position=vec4(xy*2.-1.,.99999,1.);
})";
static const char *sky=R"(
in vec2 xy;
uniform mat4 inv,VP;
uniform vec3 eye,top;
uniform float jump;
uniform sampler2D reflectedScene;
out vec4 outColor;
float starField(vec2 uv){
    vec2 id=floor(uv),q=fract(uv)-.5;
    float a=hash(id);
    vec2 dp=abs(q-.65*(vec2(a,hash(id+8.2))-.5));
    float r=length(dp);
    float shine=1.-smoothstep(.006,.036+a*.044,r);
    if(a>.919)shine+=.73*(1.-smoothstep(.0,.019,dp.x*dp.y*6.+r*.055));
    return step(.675,a)*shine*(.67+.33*sin(14.1*a+time*2.75));
}
float shootingStar(vec2 p,float seed){
    float t=time*.268+seed;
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
    vec3 col=mix(haze,top,smoothstep(-.046,.206,d.y));
    vec2 uv=d.xy/max(.25,-d.z);
    if(place==1 && theme==2){
        col=mix(vec3(.267,.232,.64),vec3(.033,.054,.243),smoothstep(-.025,.16,d.y));
        float halo=length(uv-vec2(-.086,.075));
        col+=vec3(.58,.291,.051)*exp(-halo*19.5);
    }
    if(place==3 && theme==2){
        float clouds=noise(uv*vec2(14.,29.)+time*.017)+.38*noise(uv*vec2(27.,51.));
        float layers=floor(clouds*4.)/4.;
        col=mix(vec3(.107,.187,.441),vec3(.023,.054,.237),smoothstep(-.036,.146,d.y));
        col+=layers*vec3(.029,.031,.124);
        col+=vec3(.328,.216,.082)*exp(-length(uv-vec2(.064,.039))*11.5);
    }
    if(theme==2){
        float stars=starField(uv*52.)+.56*starField(uv*103.+17.);
        stars+=shootingStar(uv,.031)+shootingStar(uv,.386)+shootingStar(uv,.717);
        col+=stars*vec3(1.,.89,.55);
        col+=.035*noise(uv*26.)*vec3(.21,.91,1.);
    }else{
        vec2 p=uv*vec2(4.72,10.8)+vec2(time*.017,1.12);
        float n=noise(p*1.24)+.47*noise(p*2.46+11.)+.19*noise(p*4.71);
        float cloud=smoothstep(.956,1.015,n+.088*noise(p*9.24));
        vec3 base=theme==1?vec3(1.,.79,.64):vec3(.84,.924,.978);
        col=mix(col,mix(base,vec3(1.,.989,.931),smoothstep(.94,1.21,n)),cloud*.895);
        float sun=length(uv-vec2(place==1?.109:-.088,theme==1?.112:.227));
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
    if(place==4){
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
    float ao=exp(-dot(q,q)*1.73)*(.232-jump*.253);
    ao+=.202*(1.-smoothstep(.05,.65,length(q*vec2(1.,1.94))))*(1.-jump);
    c*=vec3(1.)-ao*vec3(1.13,1.024,.72);
    c*=mix(vec3(.648,.635,.67),vec3(1.),visibility)*lightColor;
    if(theme==2)c+=vec3(.052,.074,.052);
    if(place==4 && theme==2)c+=vec3(.173,.079,.023)*exp(-.238*length(q+vec2(0,2.38)));
    return mix(c,haze,smoothstep(4.,27.,-p.z));
}
// The mirror pass projects the same skinned meshes across the water plane.
// Perturb its texture coordinates in world space so ripples stay on the lake
// during camera movement. Transparent black represents empty sky.
vec3 reflection(vec3 water,vec3 p,float h,float wake){
    if(economy)return water;
    vec2 q=p.xz;
    float ripple=noise(q*vec2(3.49,11.)+vec2(-.72,.44)*time);
    float swing=.0045+.012*smoothstep(1.,9.,abs(p.z));
    vec2 uv=xy+vec2((h-.5)*1.42,(ripple-.5)*1.1+(h-.5)*.84)*swing;
    vec4 mirrored=texture(reflectedScene,uv);
    float incidence=abs(normalize(eye-p).y);
    float amount=mix(.48,.17,smoothstep(.05,.47,incidence))*(1.-wake*.83);
    vec3 tint=theme==2?vec3(.80,.93,1.):vec3(.82,.972,1.);
    return water*(1.-mirrored.a*amount)+mirrored.rgb*tint*amount;
}
vec3 sea(vec3 p){
    vec2 q=p.xz;
    vec2 wave=q*vec2(1.04,4.84);
    float h=.61*noise(wave+time*vec2(.36,-.22))+.39*noise(wave*2.91-time*vec2(.49,.61));
    float wake=smoothstep(.645,.751,h);
    float far=smoothstep(2.1,18.,-q.y);
    vec3 nearColor=theme==2?vec3(.023,.202,.292):vec3(.056,.578,.691);
    vec3 farColor=theme==2?vec3(.219,.293,.551):vec3(.474,.82,.883);
    vec3 water=mix(nearColor,farColor,far);
    water+=vec3(.028,.123,.142)*(h*1.874-.43)+wake*vec3(.133,.357,.36);
    if(place==3){
        vec3 green=vec3(.024,.306,.296);
        vec3 lake=vec3(.026,.123,.256);
        water=mix(lake,green,smoothstep(-1.71,2.77,-p.z));
        if(theme==1)water=mix(water,vec3(.539,.266,.378),.681);
        if(theme==0)water=mix(water,vec3(.124,.61,.696),.711);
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
        return mix(water,theme==2?vec3(.044,.143,.231):haze,smoothstep(12.,33.,-p.z));
    }
    float x=q.x/max(1.,14.-p.z);
    water=reflection(water,p,h,wake);
    float moon=1.-smoothstep(.0,.057,abs(x+.086+(h-.5)*.09));
    float ring=smoothstep(.57,.66,noise(vec2(length(q)*16.-time,atan(q.x,q.y)*6.)));
    water+=vec3(.99,.657,.218)*moon*smoothstep(.34,.76,h)*.96;
    water+=vec3(.318,.631,.694)*ring*exp(-abs(length(q)-2.226)*3.74);
    water*=mix(vec3(1.),lightColor,.44)*(.68+.32*shadeAt(p,vec3(0,1,0)));
    if(theme==1)water=mix(water,vec3(.625,.448,.69)*(.412+h),.669);
    return mix(water,haze,smoothstep(10.,32.,-p.z)*.65);
}
vec3 studio(vec3 d){
    vec3 dark=theme==0?vec3(.468,.786,.769):(theme==1?vec3(.912,.574,.454):vec3(.133,.163,.298));
    vec3 light=theme==0?vec3(.892,.971,.867):(theme==1?vec3(1.,.897,.731):vec3(.41,.434,.604));
    vec3 c=mix(dark,light,1.-smoothstep(.0,.654,length((xy-vec2(.5,.484))*vec2(.77,1.))));
    if(d.y<-.001){
        vec3 p=eye-d*(eye.y/d.y);
        float ao=.184*exp(-dot(p.xz,p.xz)*1.68)*(1.-jump);
        float shadow=(1.-shadeAt(p,vec3(0,1,0)))*.179;
        c*=1.-shadow-ao;
    }
    return c;
}
void main(){
    vec4 a=inv*vec4(xy*2.-1.,1.,1.);
    vec3 d=normalize(a.xyz/a.w-eye);
    vec3 c;
    gl_FragDepth=1.;
    float seaLevel=place==1?.255:(place==3?.431:0.);
    if(place==2)c=studio(d);
    else if(d.y<-(eye.y+seaLevel)/68.){
        vec3 p=eye-d*((eye.y+seaLevel)/d.y);
        vec4 clip=VP*vec4(p,1.);
        gl_FragDepth=clamp(.5+.5*clip.z/clip.w,0.,1.);
        c=(place==0||place==4)?meadow(p):sea(p);
        if(-p.z>34.)c=mix(c,skyColor(d),smoothstep(34.,50.,-p.z));
    }else c=skyColor(d);
    outColor=vec4(c,0.);
})";
static const char *glowPass=R"(#version 300 es
precision highp float;
uniform sampler2D src;
uniform vec2 stepUV;
uniform bool mask;
in vec2 xy;
out vec4 outColor;
vec3 emission(vec2 p){
    vec4 t=texture(src,p);
    if(!mask)return t.rgb;
    float weight=max(0.,1.-abs(t.a-.5)*2.45);
    return t.rgb*t.rgb*weight;
}
void main(){
    vec3 c=vec3(0.);
    float sum=0.;
    for(int i=-6;i<=6;i++){
        float w=exp(-.088*float(i*i));
        c+=emission(xy+stepUV*float(i))*w;
        sum+=w;
    }
    outColor=vec4(c/sum,1.);
})";
static const char* finish=R"(#version 300 es
precision highp float;
precision highp int;
in vec2 xy;
uniform sampler2D scene;
uniform highp sampler2D zBuffer;
uniform sampler2D glowTex;
uniform bool inkOn;
uniform vec2 pixel;
uniform bool economy;
uniform int theme,place;
out vec4 outColor;
float distanceAt(vec2 q){
    return 11.25/(75.-texture(zBuffer,q).r*74.85);
}
void main(){
    vec4 c=texture(scene,xy);
    vec3 color=c.rgb;
    float dist=distanceAt(xy);
    vec2 line=pixel*clamp(.00108/pixel.y,.73,1.93);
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
        if(inkOn){
            color=mix(color,ink,edge*.66*(1.-outside));
            color=mix(color,vec3(.193,.126,.171),outside*.375);
        }
        if(theme==2)color+=silhouette*vec3(.174,.232,.263)*(1.-outside);
    }else if(!economy){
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
        if((theme!=0||place!=0)&&place!=2){
            color+=texture(glowTex,xy).rgb*(place==3?vec3(.38,.309,.25):vec3(.53,.457,.38));
        }
    }
    vec2 q=xy-.5;
    color*=1.019-.138*dot(q,q);
    color+=(fract(52.982*fract(dot(gl_FragCoord.xy,vec2(.06711,.005837))))-.5)/255.;
    outColor=vec4(color,1.);
})";
static const char* motes=R"(#version 300 es
uniform float time,ratio,affection;
uniform mat4 VP;
out float glow;
flat out int pet;
void main(){
    pet=gl_VertexID>=46?1:0;
    if(pet==1){
        float i=float(gl_VertexID-46);
        float t=clamp((affection-.187*i)/.998,0.,1.);
        glow=smoothstep(0.,.164,t)*(1.-smoothstep(.598,1.,t));
        float side=(mod(i,2.)-.5)*2.;
        vec3 anchor=vec3(side*(.856+.221*t+.074*sin(6.28*t+i)),2.69+.73*t+.11*i,.641);
        gl_Position=VP*vec4(anchor,1.);
        gl_PointSize=ratio*(.57+.432*glow)*(33.-2.68*i);
        return;
    }
    float i=float(gl_VertexID);
    float x=fract(sin(i*46.3)*471.73+time*.017);
    float y=fract(cos(i*78.)*876.32+time*.042+.035*sin(17.*x+i));
    gl_Position=vec4(x*2.-1.,y*1.45-.95,0.,1.);
    glow=.73*pow(.5+.5*sin(time*1.96+i*25.3),2.);
    gl_PointSize=ratio*(4.+mod(i,9.));
})";
static const char* sparkle=R"(#version 300 es
precision mediump float;
in float glow;
flat in highp int pet;
out vec4 outColor;
void main(){
    if(pet==1){
        vec2 p=(gl_PointCoord-.5)*1.98;
        p.y+=.326*sqrt(abs(p.x))-.086;
        float d=length(p*vec2(1.18,1.28));
        vec3 color=mix(vec3(1.,.419,.505),vec3(1.,.786,.729),smoothstep(-.54,.67,-p.y));
        color=mix(color,vec3(1.,.94,.861),smoothstep(.712,.788,d));
        outColor=vec4(color,(1.-smoothstep(.84,.961,d))*glow);
        return;
    }
    vec2 a=abs(gl_PointCoord-.5);
    float b=smoothstep(0.,.45,.5-length(a));
    float k=1.-smoothstep(.0,.061,a.x*a.y+.073*length(a));
    outColor=vec4(1.,1.,.76,glow*max(b,k));
})";
