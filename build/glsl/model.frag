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

layout(location=0) in vec3 normal;
layout(location=1) in vec3 pos;
layout(location=2) in vec4 tint;
layout(location=3) in vec2 uv;





layout(set=0,binding=2) uniform sampler2D base;

layout(location=0) out vec4 outColor;
void main(){
    if(item.params.w<0. && pos.y<item.params.w)discard;
    vec4 c=tint*item.diffuse;
    if(((item.flags.w&2)!=0))c*=texture(base,uv);
    if(c.a<item.params.x)discard;
    vec3 n=normalize(normal);
    vec3 viewer=frame.viewer.xyz;
    if(item.params.w<0.)viewer.y=2.*item.params.w-viewer.y;
    vec3 view=normalize(viewer-pos);
    if(!((item.flags.w&1)!=0) && dot(n,view)<0.)n=-n;
    float ndl=dot(n,frame.sunDirection.xyz);
    float key=shadeAt(pos,n);
    float rim=1.-max(0.,dot(view,n));
    float up=clamp(n.y*.5+.5,0.,1.);
    float lit=smoothstep(-.16,.025,ndl);
    vec3 col;
    if(((item.flags.w&1)!=0)){
        // Two diffuse bands, a softer face terminator, protected frame.viewer.xyz highlights.
        float wrap=lit*.72+.28*smoothstep(-.06,.91,ndl);
        float sun=key*wrap;
        if(item.flags.y==1)sun=mix(.88,smoothstep(-.46,.4,ndl)*(.77+.23*key),.51);
        if(item.flags.y==2)sun=.96;
        vec3 ambient=mix(vec3(.638,.585,.644),vec3(.878,.839,.91),up);
        vec3 bright=vec3(1.055,1.013,.947);
        vec3 bounce=vec3(.072,.042,.02)*(1.-up);
        if(int(frame.state.z)==1){
            ambient*=vec3(.936,.805,.94);bright*=vec3(1.08,.93,.815);
        }else if(int(frame.state.z)==2){
            ambient*=vec3(.833,.898,.98);bright=vec3(.889,.91,1.01);
        }
        col=c.rgb*(mix(ambient,bright,sun)+bounce);
        // A narrow satin lobe on hair, a tighter highlight on small metal parts.
        float h=max(0.,dot(n,normalize(view+frame.sunDirection.xyz)));
        if(item.flags.y==4)col+=vec3(.50,.43,.26)*smoothstep(.926,.98,h)*key;
        if(item.flags.y==3)col+=c.rgb*.099*smoothstep(.79,.86,h)*key;
        float edge=smoothstep(.58,.93,rim)*smoothstep(-.3,.61,dot(n,vec3(-.68,.74,0.)));
        col+=edge*(int(frame.state.z)==2?vec3(.43,.54,.68):vec3(.45,.36,.214));
        col*=mix(.73,1.,smoothstep(-.042,.168,pos.y));
        if(int(frame.state.w)==3){
            // Cool sky fill with soft backlight from the arch and a point lamp on the skiff.
            float lantern=exp(-length(pos-vec3(-1.087,.855,-.111))*1.41);
            col+=lantern*c.rgb*vec3(.381,.202,.058);
            float kick=smoothstep(.39,.89,rim)*smoothstep(-.14,.746,dot(n,vec3(.9,.52,0.)));
            col+=kick*vec3(.352,.27,.139);
            col+=.03*c.rgb*vec3(.81,.44,.34)*up;
        }
        if(int(frame.state.w)==4 && int(frame.state.z)==2){
            col+=c.rgb*vec3(.185,.089,.032)*smoothstep(-.24,.92,n.z+.17*n.x);
        }
        col=col*.982+vec3(.012,.008,.017);
    }else{
        vec3 baseColor=c.rgb;
        if(int(frame.state.z)==1 && (item.flags.x==2 || item.flags.x==1)){
            float leaf=smoothstep(.01,.13,c.g-c.r);
            baseColor=mix(baseColor,vec3(1.21*c.g,.768*c.g,.31*c.g),leaf*.89);
        }
        if(item.flags.x==4){
            baseColor+=vec3(.24,.185,.13)*smoothstep(.76,.84,noise(vec2(pos.x*13.,pos.y*3.+frame.state.x*2.5)));
        }
        float diffuse=.70*lit+.30*smoothstep(0.,.88,ndl);
        float sun=diffuse*key;
        vec3 indirect=mix(vec3(.591,.57,.614),vec3(.836,.825,.866),up);
        col=baseColor*mix(indirect,vec3(1.068,1.036,.934),sun);
        col*=mix(.737,1.,smoothstep(-.03,.21,pos.y));
        col*=frame.sunColor.xyz;
        if(int(frame.state.z)==2)col+=vec3(.04,.125,.133)*up*rim;
        if(item.flags.x==3)col=int(frame.state.z)==0?vec3(.95,.827,.55):vec3(1.,.848,.44);
        float fog=smoothstep(1.,14.,-pos.z)*.41+smoothstep(10.,39.,-pos.z)*.365;
        if(int(frame.state.w)==1)fog*=.68;
        col=mix(col,frame.horizon.xyz,fog);
        if(item.flags.x==5)col=baseColor*(.926+.174*max(0.,dot(n,vec3(-.5,.66,.56))))+vec3(.068,.062,.054);
        if(item.flags.x==6)col=baseColor*(1.09+.19*sin(frame.state.x*2.+pos.x*4.+pos.z));
        if(item.flags.x==7){
            // Painted timbers and brass edge; keep the deck shadowed under the shoes.
            float spark=exp(-length(pos-vec3(-1.08,.85,-.13))*1.176);
            col=mix(col,c.rgb*.841,.36)+vec3(.448,.265,.081)*spark;
            col+=vec3(.247,.16,.045)*smoothstep(.69,.91,rim);
            col*=1.-.231*exp(-dot(pos.xz,pos.xz)*2.434);
            col=mix(vec3(.052,.287,.35),col,smoothstep(-.522,-.251,pos.y));
        }
        if(item.flags.x==8){
            // Tint.r is the distance across the inset edge. Tint.g runs along the crescent.
            float lip=tint.r;
            float mottle=noise(pos.xy*2.59)+.31*noise(pos.xy*6.1);
            float crater=smoothstep(.832,.96,mottle);
            vec3 cream=mix(vec3(1.,.693,.274),vec3(1.015,.951,.576),smoothstep(.1,5.6,pos.y));
            cream-=vec3(.018,.093,.072)*crater;
            cream+=vec3(.091,.082,.063)*smoothstep(.79,.97,lip);
            float flow=noise(vec2(lip*33.,tint.g*49.-frame.state.x*1.17));
            float fleck=smoothstep(.689,.827,flow+.134*noise(vec2(lip*81.,tint.g*93.-frame.state.x*1.71)));
            vec3 stream=mix(vec3(.241,.618,1.),vec3(.735,.993,1.),
                smoothstep(.003,.275,lip)+fleck*.526);
            stream+=.185*vec3(.743,.912,1.)*(1.-smoothstep(.0,.034,lip));
            col=mix(stream,cream,smoothstep(.122,.15,lip));
            col+=vec3(.08,.129,.109)*(1.-smoothstep(.153,.253,lip))*smoothstep(.075,.154,lip);
            col+=vec3(.091,.067,.038)*(1.-smoothstep(.0,.39,tint.b));
            if(int(frame.state.z)==0)col=mix(col,vec3(.91,.982,1.),.31);
            if(int(frame.state.z)==1)col*=vec3(1.,.927,.871);
        }
        if(item.flags.x==9){
            col=c.rgb*vec3(.82,.98,.992)+vec3(.041,.036,.083)*up;
            if(int(frame.state.z)!=2)col=mix(col*1.16,frame.horizon.xyz,.49);
        }
        if(item.flags.x==10){
            float sheen=dot(n,normalize(view+frame.sunDirection.xyz+vec3(.0,.16,.0)));
            float wax=smoothstep(.093,.34,c.r-c.g);
            col+=wax*vec3(.184,.128,.054)*smoothstep(.902,.934,sheen)*key;
            col+=wax*vec3(.089,.079,.035)*smoothstep(.968,.979,sheen)*key;
            col+=vec3(.046,.012,.0)*wax*rim;
        }
        if(item.flags.x==11)col+=vec3(.131,.102,.009)*max(0.,c.r-c.b)*smoothstep(-.181,.396,ndl);
        if(int(frame.state.w)==4 && int(frame.state.z)==2 && item.flags.x!=3){
            // Warm pools beneath the festoon lights spill onto the vegetables.
            vec3 lightDelta=vec3(abs(pos.x)-1.62,pos.y-2.11,pos.z+2.38);
            float glowFalloff=1./(1.+.264*dot(lightDelta,lightDelta));
            col+=baseColor*vec3(.674,.342,.085)*glowFalloff*(.71+.29*up);
            col+=vec3(.046,.086,.107)*smoothstep(.396,.921,rim)*up;
        }
        if(int(frame.state.w)==1 && item.flags.x==0){
            float lamp=length(abs(pos.xz)-vec2(1.554,1.013));
            col+=vec3(.33,.196,.064)*exp(-lamp*1.631);
            if(abs(pos.y)<.022)col*=1.-.25*exp(-dot(pos.xz,pos.xz)*1.65);
        }
        if(item.flags.x==12)col=baseColor*(.858+.245*rim+.147*key);
    }
    outColor=vec4(col,(item.params.w<0.||((item.flags.w&1)!=0))?1.:((item.flags.x==3 || item.flags.x==5 || item.flags.x==6 || item.flags.x==12)?.5:(item.flags.x==8?.19:0.)));
}
