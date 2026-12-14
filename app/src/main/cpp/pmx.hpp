// Small PMX 2.0/2.1 reader for the local viewer. Measured in PMX units, +Z faces the camera here.
#pragma once
#include "model.hpp"
#include <cstring>
using std::string;
struct Reader {
    const unsigned char* cursor;
    size_t left;
    bool utf8=true;
    const unsigned char* take(size_t n){
        require(n<=left,"short record");
        const auto p=cursor;cursor+=n;left-=n;return p;
    }
    template<class T> T next(){T val;memcpy(&val,take(sizeof(T)),sizeof(T));return val;}
    int byte(){return next<uint8_t>();}
    int count(int limit){int n=next<int32_t>();require(n>=0&&n<=limit,"invalid count");return n;}
    int index(int s,bool positive=false){
        if(s==1)return positive?byte():next<int8_t>();
        if(s==2)return positive?next<uint16_t>():next<int16_t>();
        require(s==4,"index size");return next<int32_t>();
    }
    vec3 point(){
        vec3 v=next<vec3>();v.z=-v.z;
        require(all(lessThan(abs(v),vec3(100000))),"invalid point");
        return v;
    }
    string text(){
        int size=count(1<<20);
        const auto raw=take(size);
        if(utf8)return string((const char*)raw,size);
        require(size%2==0,"UTF16");
        string s;
        for(int i=0;i<size;i+=2){
            unsigned c=raw[i]+raw[i+1]*256;
            if(c<128)s+=char(c);
            else if(c<2048){s+=char(192|(c>>6));s+=char(128|(c&63));}
            else {s+=char(224|(c>>12));s+=char(128|((c>>6)&63));s+=char(128|(c&63));}
        }
        return s;
    }
};
struct Pmx {
    struct Bone {
        string name;
        int parent;
        vec3 center;
        mat4 local{1},global{1};
        int visited=0;
    };
    struct Shape {
        string name;
        vector<std::pair<int,vec3>> offsets;
        vector<std::pair<int,float>> groups;
    };
    struct Section {
        int start,count;
        GLuint texture;
        vec4 diffuse;
        int type;
    };
    vector<Bone> bones;
    std::map<string,int> named;
    vector<Shape> morphs;
    vector<mat4> palette;
    GpuAssets* gpu;
    vec3 expression{0};
    vector<Section> sections;
    vector<GLuint> images;
    vector<int> order;
    Draw geometry;
    mat4 transform{1},fit{1};
    float jump=0, radius=0;
    static string normalized(string name){
        std::replace(name.begin(),name.end(),'\\','/');
        // Canonicalize only inside the in-memory directory. There is no file I/O.
        string result;
        for(size_t i=0;i<name.size();){
            auto end=name.find('/',i);
            if(end==string::npos)end=name.size();
            string segment=name.substr(i,end-i);
            i=end+1;
            if(segment.empty()||segment==".")continue;
            if(segment==".."){
                auto previous=result.rfind('/');
                result.resize(previous==string::npos?0:previous);
            }else{
                if(!result.empty())result+='/';
                result+=segment;
            }
        }
        return result;
    }
    explicit Pmx(GpuAssets* gpu=nullptr):gpu(gpu),geometry(gpu){}
    ~Pmx(){
        if(gpu){for(auto id:images)gpu->freeImage(id);}
        else if(!images.empty())glDeleteTextures(images.size(),images.data());
    }
    // The avatar cache contains PNG/JPEG bytes. It never resolves an external path.
    GLuint texture(Reader image,int& pixels){
        int w=0,h=0,n=0;
        require(image.left && stbi_info_from_memory(image.cursor,int(image.left),&w,&h,&n)
            && w>0 && h>0 && w<=4096 && h<=4096 && w*h<=pixels,"texture");
        pixels-=w*h;
        std::unique_ptr<stbi_uc,decltype(&stbi_image_free)> mem(stbi_load_from_memory(image.cursor,int(image.left),&w,&h,&n,4),stbi_image_free);
        auto p=mem.get();
        require(p,"PNG / JPEG");
        // A complete set of 2048 maps would consume well over 130 MB for a single figure.
        while(w>1024 && h>1024 && w%2==0 && h%2==0){
            for(int y=0;y<h/2;y++)for(int x=0;x<w/2;x++){
                auto q=p+(2*y*w+2*x)*4;
                for(int c=0;c<4;c++)p[(y*w/2+x)*4+c]=(q[c]+q[c+4]+q[c+w*4]+q[c+w*4+4]+2)/4;
            }
            w/=2;h/=2;
        }
        if(gpu){images.push_back(gpu->image(w,h,p));return images.back();}
        GLuint tex;glGenTextures(1,&tex);images.push_back(tex);
        glBindTexture(GL_TEXTURE_2D,tex);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,p);
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        return tex;
    }
    void visit(int i,int depth){
        if(i<0)return;
        require(i<int(bones.size()) && depth<128,"bone depth");
        Bone& b=bones[i];
        if(b.visited==2)return;
        require(!b.visited,"bone loop");b.visited=1;
        visit(b.parent,depth+1);order.push_back(i);b.visited=2;
    }
    void expand(int i,vector<vec3>& acc,float f,int depth,int& budget){
        require(depth<8 && --budget>=0 && i>=0 && i<int(morphs.size()),"morph loop");
        auto& m=morphs[i];
        for(auto& pair:m.offsets)acc[pair.first]+=f*pair.second;
        for(auto& g:m.groups)expand(g.first,acc,f*g.second,depth+1,budget);
    }
    void load(const Bytes& bytes,int variant){
        Reader cache{bytes.data(),bytes.size()};
        auto magic=cache.take(4);
        bool multi=!memcmp(magic,"MPK2",4);
        require(multi||!memcmp(magic,"MPK1",4),"package");
        int variants=multi?cache.count(256):1;
        require(variant>=0&&variant<variants,"invalid variant");
        std::map<string,Reader> files;
        Reader r{nullptr,0};
        string prefix;
        int slot=0;
        while(cache.left){
            require(files.size()<2048,"file limit");
            string name=normalized(cache.text());
            size_t n=cache.count(64*1024*1024);
            Reader item{cache.take(n),n};
            if(slot==variant){
                r=item;
                auto slash=name.rfind('/');
                if(multi&&slash!=string::npos)prefix=name.substr(0,slash+1);
            }else if(slot>=variants)files[name]=item;
            slot++;
        }
        require(r.cursor&&slot>=variants,"incomplete package");
        require(memcmp(r.take(4),"PMX ",4)==0,"PMX");
        float version=r.next<float>();
        require(version>=1.99f && version<=2.11f && r.byte()==8,"PMX version");
        r.utf8=r.byte()!=0;
        int uv=r.byte(),vi=r.byte(),ti=r.byte(),mi=r.byte(),bi=r.byte(),fi=r.byte(),ri=r.byte();
        require(uv<=4,"uv");
        for(int s:{vi,ti,mi,bi,fi,ri})require(s==1||s==2||s==4,"size");
        for(int i=0;i<4;i++)r.text();
        int nv=r.count(180000);
        require(nv>0,"empty");
        vector<Vertex> base(nv);
        vec3 lo(1e6f),hi(-1e6f);
        for(auto& v:base){
            v.p=r.point();v.n=r.point();v.color=vec4(1);
            lo=min(lo,v.p);hi=max(hi,v.p);
            v.uv=r.next<vec2>();r.take(uv*16);
            int mode=r.byte();require(mode<=4,"weight mode");
            int count=mode==0?1:((mode==1||mode==3)?2:4);
            v.joints=v.weights=vec4(0);
            for(int i=0;i<count;i++)v.joints[i]=r.index(bi);
            if(count==1)v.weights.x=1;
            if(count==2){v.weights.x=r.next<float>();v.weights.y=1-v.weights.x;}
            if(count==4)v.weights=r.next<vec4>();
            if(mode==3)r.take(36);
            r.take(4);
        }
        float height=hi.y-lo.y;
        require(height>.001f,"height");
        for(const auto& v:base)radius=std::max(radius,length(vec2(v.p.x,v.p.z))*3.48f/height);
        fit=scale(mat4(1),vec3(3.48f/height))*translate(mat4(1),vec3(0,-lo.y,0));
        vector<unsigned> idx(r.count(1800000));
        for(auto& j:idx){j=r.index(vi,true);require(j<base.size(),"vertex");}
        vector<string> paths(r.count(256));
        for(auto& path:paths)path=normalized(prefix+r.text());
        std::map<int,GLuint> textures;
        int pixels=48*1024*1024;
        int materials=r.count(384),start=0;
        for(int j=0;j<materials;j++){
            string name=r.text();r.text();
            vec4 rgba=r.next<vec4>();r.take(49);
            int id=r.index(ti);r.take(ti+1);
            r.take(r.byte()?1:ti);
            r.text();int n=r.count(idx.size()-start);
            require(n%3==0,"material indices");
            GLuint tex=0;
            if(id>=0){
                require(id<int(paths.size()),"texture index");
                auto it=files.find(paths[id]);
                require(it!=files.end(),"missing embedded texture");
                if(!textures.count(id))textures[id]=texture(it->second,pixels);
                tex=textures[id];
            }
            int type=0;
            if(name=="颜"||name=="面"||name=="脸"||name=="口"||name=="眉")type=1;
            else if(name.find("目")!=string::npos||name=="眼神光"||name=="齿"||name=="舌")type=2;
            else if(name=="头"||name=="发"||name=="耳朵"||name=="尾巴")type=3;
            else if(name=="铃铛"||name=="头饰"||name=="包饰")type=4;
            sections.push_back({start,n,tex,rgba,type});start+=n;
        }
        require(start==int(idx.size())&&start,"material counts");
        bones.resize(r.count(2048));
        for(int i=0;i<int(bones.size());i++){
            Bone& b=bones[i];b.name=r.text();r.text();
            named[b.name]=i;b.center=r.point();b.parent=r.index(bi);r.take(4);
            int flags=r.next<uint16_t>();
            r.take(flags&1?bi:12);
            if(flags&768)r.take(bi+4);
            if(flags&1024)r.take(12);
            if(flags&2048)r.take(24);
            if(flags&8192)r.take(4);
            if(flags&32){
                r.take(bi+8);
                for(int links=r.count(2048);links;--links){r.take(bi);if(r.byte())r.take(24);}
            }
        }
        for(int i=0;i<int(bones.size());i++)visit(i,0);
        for(auto& v:base)for(int i=0;i<4;i++){
            if(v.weights[i]==0)v.joints[i]=0;
            require(v.joints[i]>=0&&v.joints[i]<bones.size()&&abs(v.weights[i])<=2,"bone index");
        }
        morphs.resize(r.count(4096));
        int total=0;
        for(auto& shape:morphs){
            shape.name=r.text();r.text();r.byte();int k=r.byte();
            int n=r.count(200000);total+=n;require(total<1500000 && k<=10,"morph count");
            if(k==0){
                for(int l=0;l<n;l++){
                    int id=r.index(fi);float f=r.next<float>();shape.groups.emplace_back(id,f);
                }
            }else if(k==1){
                for(int l=0;l<n;l++){
                    int id=r.index(vi,true);require(id>=0 && id<nv,"morph vertex");
                    shape.offsets.emplace_back(id,r.point());
                }
            }else{
                int stride[]={0,0,bi+28,vi+16,vi+16,vi+16,vi+16,vi+16,mi+113,fi+4,ri+25};
                r.take(n*stride[k]);
            }
        }
        vector<vec3> blink(nv,vec3(0)),smile=blink,mouth=blink;
        vector<vec3> corner(nv,vec3(0)),grin=blink,wa=blink,ah=blink;
        int budget=512;
        for(int i=0;i<int(morphs.size());i++){
            auto& name=morphs[i].name;
            if(name=="まばたき")expand(i,blink,1,0,budget);
            else if(name=="笑い")expand(i,smile,1,0,budget);
            else if(name=="口角上げ")expand(i,corner,1,0,budget);
            else if(name=="にやり")expand(i,grin,1,0,budget);
            else if(name=="ワ")expand(i,wa,1,0,budget);
            else if(name=="あ")expand(i,ah,1,0,budget);
        }
        bool hasCorner=false,hasGrin=false,hasWa=false;
        for(int i=0;i<nv;i++){
            if(dot(corner[i],corner[i])>1e-10f)hasCorner=true;
            if(dot(grin[i],grin[i])>1e-10f)hasGrin=true;
            if(dot(wa[i],wa[i])>1e-10f)hasWa=true;
        }
        for(int i=0;i<nv;i++){
            vec3 warm=hasCorner?corner[i]*0.38f:(hasGrin?grin[i]*0.32f:vec3(0));
            smile[i]+=warm;
            mouth[i]=(hasWa?wa[i]:ah[i])*0.85f;
            base[i].p+=hasCorner?corner[i]*0.14f:(hasGrin?grin[i]*0.12f:vec3(0));
        }
        vector<Shape>().swap(morphs);
        palette.resize(bones.size());
        vector<Delta> deltas;
        deltas.reserve(nv);
        for(int i=0;i<nv;i++)deltas.push_back({blink[i],smile[i],mouth[i]});
        geometry.upload(base,idx,bones.size(),deltas);
    }
    void turn(const string& name,float x,float y,float z){
        auto it=named.find(name);if(it==named.end())return;
        auto& b=bones[it->second];
        b.local=translate(mat4(1),b.center)*mat4_cast(quat(radians(vec3(x,y,z))))*translate(mat4(1),-b.center);
    }
    // A bone's centre is a bind-pose point. Transform it with the same
    // palette used by the skinned mesh, including arm, torso and wrist.
    vec3 perch()const{
        for(const char* name:{"左人指３","左人指２","左人指１","左手首"}){
            auto it=named.find(name);
            if(it==named.end())continue;
            int i=it->second;
            return vec3(transform*palette[i]*vec4(bones[i].center,1))+vec3(.044f,.075f,.018f);
        }
        return vec3(.949f,1.864f,.47f);
    }
    void animate(int action,float elapsed,float t){
        for(auto& b:bones)b.local=mat4(1);
        auto ease=[&](float a,float b){return smoothstep(a,b,elapsed);};
        auto bell=[&](float a,float b,float c,float d){return ease(a,b)*(1.f-ease(c,d));};
        auto pulse=[&](float phase,float center,float width){
            return 1.f-smoothstep(width*.18f,width,abs(phase-center));
        };

        // Layered organic breathing + gentle asymmetric weight sway
        float breath=sin(t*1.92f),breath2=sin(t*1.92f-.55f);
        float sway=sin(t*.86f),sway2=cos(t*.53f);
        float gaze=sin(t*.74f)+.35f*sin(t*1.63f+1.1f);
        float nod=1.8f*breath,look=4.6f*gaze,tilt=2.2f*sway+.9f*sin(t*1.37f);
        float eyeYaw=4.2f*sin(t*.74f+.45f)+2.4f*sin(t*2.1f),eyePitch=1.2f*sin(t*1.15f);
        float waistYaw=1.6f*sway,waistLean=1.4f*sway2;
        float chestNod=1.3f*breath2,chestYaw=1.9f*sway,chestTilt=-1.5f*sway;
        float shoulderL=1.4f*breath2,shoulderR=1.4f*breath2;
        float armFwdL=9.f,armFwdR=9.f;
        float armYawL=-10.f,armYawR=10.f;
        float armDownL=-45.f+1.8f*breath2,armDownR=45.f-1.8f*breath2;
        float elbowL=14.f+2.5f*breath2,elbowR=14.f+2.5f*breath2;
        float elbowYawL=-12.f,elbowYawR=12.f;
        float wristPitchL=0.f,wristPitchR=0.f;
        float wristYawL=7.f,wristYawR=-7.f;
        float wristRollL=-5.f,wristRollR=5.f;
        float curlL=.68f,curlR=.68f,indexCurlL=.52f,indexCurlR=.52f;
        float legL=0.f,legR=0.f,kneeL=0.f,kneeR=0.f,ankleL=0.f,ankleR=0.f;
        float hipSway=1.1f*sway,spin=0.f;
        jump=0.f;
        float vertical=1.f+.007f*breath;

        // Non-metronomic blink cycle (7.6s): natural single blink + occasional double blink
        float bCycle=fmod(t,7.6f);
        float shut=std::max(pulse(bCycle,1.45f,.115f),
                            std::max(pulse(bCycle,4.85f,.105f),pulse(bCycle,5.20f,.105f)));
        float happy=0.f,open=0.f,pat=0.f,rest=0.f,reach=0.f,offer=0.f;

        // Periodic curious idle micro-expression & head tilt (9.8s cycle)
        float idle=fmod(t,9.8f);
        float attention=smoothstep(3.6f,4.35f,idle)-smoothstep(6.2f,7.25f,idle);
        if(action<0){
            look+=11.f*attention;
            tilt+=7.5f*attention;
            nod-=3.2f*attention;
            eyeYaw+=6.5f*attention;
            eyePitch-=2.2f*attention;
            happy+=.16f*attention;
        }

        if(action==1){
            // Wave: joyful shoulder lift, warm head tilt, delayed elbow/wrist wave
            float f=bell(0.f,.36f,1.58f,2.02f);
            float w=sin(elapsed*10.5f-.55f);
            chestTilt+=f*4.5f;chestYaw-=f*6.f;
            tilt+=f*10.5f;look+=f*4.f;nod-=f*3.f;
            eyeYaw-=f*3.f;eyePitch-=f*1.5f;
            shoulderL+=f*15.f;shoulderR-=f*3.f;
            armFwdL+=f*10.f;armDownL+=f*(78.f+8.f*sin(elapsed*10.5f));armYawL-=f*14.f;
            elbowL+=f*(48.f+13.f*w);
            wristPitchL-=f*(28.f+8.f*w);wristRollL+=f*(18.f*w);
            armDownR-=f*5.f;elbowR+=f*6.f;
            curlL=mix(curlL,.18f,f);indexCurlL=mix(indexCurlL,.12f,f);
            happy=.58f*f;open=.36f*f;
        }else if(action==2){
            // Jump: crouch anticipation, asymmetric leg tuck, wide joyful arms, soft landing
            float prep=bell(0.f,.14f,.14f,.24f);
            float u=clamp((elapsed-.19f)/.68f,0.f,1.f);
            jump=2.24f*u*(1.f-u);
            float air=bell(.13f,.36f,.80f,1.08f);
            float land=bell(.82f,.95f,.95f,1.18f);
            vertical-=.078f*prep+.064f*land;
            chestNod+=11.f*prep-7.f*air+6.f*land;
            nod+=8.f*prep-9.f*air+4.f*land;
            eyePitch-=5.5f*air;
            shoulderL+=16.f*air-4.f*prep;shoulderR+=16.f*air-4.f*prep;
            armFwdL+=14.f*prep-4.f*air;armFwdR+=14.f*prep-4.f*air;
            armDownL+=104.f*air-14.f*prep;armDownR-=104.f*air-14.f*prep;
            elbowL+=12.f*prep+8.f*air;elbowR+=12.f*prep+8.f*air;
            legL=22.f*prep+34.f*air+14.f*land;
            legR=22.f*prep+22.f*air+14.f*land;
            kneeL=42.f*prep+68.f*air+28.f*land;
            kneeR=42.f*prep+44.f*air+28.f*land;
            ankleL=-16.f*prep+28.f*air-10.f*land;
            ankleR=-16.f*prep+22.f*air-10.f*land;
            curlL=mix(curlL,.15f,air);curlR=mix(curlR,.15f,air);
            indexCurlL=mix(indexCurlL,.10f,air);indexCurlR=mix(indexCurlR,.10f,air);
            happy=.92f*air;open=.56f*air;
        }else if(action==3){
            // Spin: anticipation twist, 360 turn with head spotting, dance pose
            float prep=bell(0.f,.14f,.18f,.38f);
            float f=bell(.06f,.38f,1.22f,1.68f);
            float spot=sin(clamp((elapsed-.14f)/1.36f,0.f,1.f)*3.14159f);
            spin=360.f*ease(.12f,1.48f)-20.f*prep;
            jump=.15f*f;
            chestYaw+=14.f*prep-10.f*spot;
            look+=18.f*prep-22.f*spot;
            eyeYaw+=6.f*prep-9.f*spot;
            tilt-=8.f*f;
            shoulderL+=11.f*f;shoulderR+=9.f*f;
            armDownL+=56.f*f;armDownR-=44.f*f;
            armFwdL+=14.f*f;armFwdR-=4.f*f;
            elbowL+=16.f*f;elbowR+=24.f*f;
            legR=20.f*f;kneeR=36.f*f;ankleR=22.f*f;
            curlL=mix(curlL,.22f,f);curlR=mix(curlR,.26f,f);
            indexCurlL=mix(indexCurlL,.12f,f);indexCurlR=mix(indexCurlR,.14f,f);
            happy=.76f*f;open=.26f*f;
        }else if(action==4){
            // Nap: cozy forward droop, heavy eyelids, slow nodding, gentle startle wake-up
            float f=bell(0.f,.70f,3.42f,4.10f);
            float wake=bell(3.18f,3.44f,3.62f,3.98f);
            rest=f*(1.f-.65f*wake);
            chestNod+=6.5f*rest;waistLean-=4.5f*rest;
            tilt-=14.f*rest;nod+=rest*(13.5f-2.8f*breath)-9.f*wake;
            look*=1.f-f;
            eyePitch+=6.f*f*(1.f-wake);
            float drowsy=smoothstep(.42f,1.05f,elapsed)*(1.f-smoothstep(3.25f,3.55f,elapsed));
            float flutter=.5f+.5f*sin(elapsed*6.2f);
            shut=mix(shut,clamp(.58f+.42f*smoothstep(.95f,1.45f,elapsed)+.16f*(1.f-flutter)*drowsy,0.f,1.f),f*(1.f-wake));
            shoulderL-=8.5f*rest;shoulderR-=8.5f*rest;
            armFwdL-=4.f*rest;armFwdR-=4.f*rest;
            armDownL-=5.f*rest;armDownR+=5.f*rest;
            elbowL+=10.f*rest;elbowR+=10.f*rest;
            vertical-=.038f*rest;
        }else if(action==5){
            // Pet: affectionate soft nuzzle sway, happy shrug, warm full smile
            pat=bell(0.f,.34f,1.38f,1.78f);
            happy=pat;open=.25f*pat;
            float nuzzle=sin(elapsed*5.2f-.35f);
            chestNod-=3.5f*pat;chestTilt+=3.5f*pat*nuzzle;
            nod-=pat*(6.f+2.4f*cos(elapsed*5.6f));
            tilt+=pat*9.5f*nuzzle;
            look+=pat*4.5f*sin(elapsed*2.8f);
            eyePitch-=4.f*pat;
            shoulderL+=7.5f*pat;shoulderR+=7.5f*pat;
            armDownL+=9.f*pat;armDownR-=9.f*pat;
            elbowL+=12.f*pat;elbowR+=12.f*pat;
            vertical-=.024f*pat;
        }else if(action==6){
            // Butterfly: active eye + neck + head tracking, left hand perch, right hand wonder
            reach=bell(.33f,1.24f,3.52f,4.44f);
            offer=reach*(1.f-ease(2.983f,3.75f));
            float focus=bell(0.f,.486f,3.946f,4.7f);
            float release=bell(3.052f,3.51f,3.58f,4.38f);
            float trackYaw=-14.f+38.f*ease(.24f,1.36f)+7.f*release-42.f*ease(3.49f,4.36f);
            float trackPitch=-10.f+22.f*offer-6.f*release;
            look=mix(look,trackYaw,focus);
            nod=mix(nod,trackPitch,focus);
            eyeYaw=mix(eyeYaw,clamp(trackYaw*.32f,-9.f,9.f),focus);
            eyePitch=mix(eyePitch,clamp(trackPitch*.35f,-7.f,7.f),focus);
            tilt+=7.13f*offer-3.8f*release;
            chestYaw+=6.f*reach;chestNod-=3.f*offer;
            shoulderL+=11.f*reach;shoulderR+=4.f*offer;
            armDownL+=48.f*reach+15.f*release;armFwdL+=14.f*reach;armYawL-=11.f*reach;
            elbowL+=36.f*reach;wristPitchL+=8.2f*reach-8.6f*release;wristRollL+=13.f*release-7.f*reach;
            armDownR-=18.f*offer;armFwdR+=18.f*offer;elbowR+=34.f*offer;
            curlL=mix(curlL,.28f,reach);indexCurlL=mix(indexCurlL,0.f,reach);
            curlR=mix(curlR,.42f,offer);
            open=.22f*focus;
            happy=.96f*(ease(2.10f,2.52f)-ease(2.78f,3.20f))+.28f*offer;
        }

        // Spine S-curve & head-neck lag distribution
        turn("腰",0,waistYaw*.5f,hipSway);
        turn("上半身",waistLean,waistYaw,hipSway*.45f);
        turn("上半身2",chestNod,chestYaw,chestTilt);
        turn("首",nod*.36f,look*.36f,tilt*.36f);
        turn("頭",nod*.64f,look*.64f,tilt*.64f);
        turn("左目",eyePitch,eyeYaw,0);
        turn("右目",eyePitch,eyeYaw,0);

        // Secondary motion drivers (ear twitch, landing impulse, spin centrifugal trail)
        float twitch=action<0?sin(17.f*(idle-4.32f))*
            (smoothstep(4.32f,4.46f,idle)-smoothstep(4.61f,4.97f,idle)):0.f;
        auto impulse=[&](float start){
            float u=std::max(0.f,elapsed-start);
            return std::exp(-6.2f*u)*sin(u*18.6f);
        };
        float spring=action==2?(impulse(.157f)-impulse(.839f))*(1.f-ease(1.24f,1.35f)):0.f;
        float trail=action==3?(ease(.12f,.69f)-ease(.92f,1.59f)):0.f;
        float pace=1.f-rest*.84f;
        float wag=pace*(17.f*sin(t*2.8f)+pat*14.f*sin(10.5f*elapsed));

        turn("Tail",0,wag,0);
        turn("Tail2",2.f*breath,wag*.65f,0);
        turn("Tail_B_A01_1",spring*8.f,wag,0);
        turn("Tail_B_A01_2",spring*6.f,wag*.75f,0);
        turn("Tail_B_A01_3",2.5f*breath,wag*.55f,0);
        turn("Tail_B_A02_1",3.f*breath,7.f*pace*sin(t*2.8f-.46f),0);
        turn("Tail_B_A02_2",2.f*breath,5.f*pace*sin(t*2.8f-.82f),0);
        turn("Tail_B_A03_1",2.f*breath,5.f*pace*sin(t*2.8f-.86f),0);
        turn("lingdang",2.3f*breath+spring*17.f,0,-tilt*.61f+trail*11.f);
        turn("前发",1.8f*breath+spring*6.f,0,-tilt*.22f);
        turn("前发2",1.4f*sin(t*1.92f-.6f)+spring*5.f,0,0);
        turn("后发",2.4f*breath2+spring*8.f+trail*7.f,0,-tilt*.35f);
        turn("后发2",2.2f*sin(t*1.92f-.8f)+spring*6.f+trail*6.f,0,0);
        turn("发up",1.5f*breath,gaze*2.f,0);
        turn("Hair_CB_A01",2.2f*breath2+spring*8.f+trail*9.f,0,-tilt*.3f);
        turn("Hair_CF_A01",1.6f*breath2+spring*5.f,0,-tilt*.25f);
        turn("fagu",1.f*breath,0,-tilt*.2f);

        for(int s:{-1,1}){
            bool left=s>0;
            string prefix=left?"左":"右";
            turn(prefix+"肩",0,0,s*(left?shoulderL:shoulderR));
            turn(prefix+"腕",-(left?armFwdL:armFwdR),left?armYawL:armYawR,left?armDownL:armDownR);
            turn(prefix+"ひじ",0,left?elbowYawL:elbowYawR,s*(left?elbowL:elbowR));
            turn(prefix+"手首",left?wristPitchL:wristPitchR,left?wristYawL:wristYawR,left?wristRollL:wristRollR);

            float baseCurl=left?curlL:curlR;
            float idxCurl=left?indexCurlL:indexCurlR;
            for(const string finger:{"人指","中指","薬指","小指"}){
                float curl=baseCurl;
                if(finger=="人指")curl=idxCurl;
                else if(finger=="中指")curl=baseCurl*.86f;
                else if(finger=="薬指")curl=baseCurl*1.04f;
                else if(finger=="小指")curl=baseCurl*1.16f;
                turn(prefix+finger+"１",0,0,-s*25.f*curl);
                turn(prefix+finger+"２",0,0,-s*38.f*curl);
                turn(prefix+finger+"３",0,0,-s*16.f*curl);
            }
            turn(prefix+"親指１",0,14.f*s*baseCurl,-s*9.f*baseCurl);
            turn(prefix+"親指２",0,8.f*s*baseCurl,-s*12.f*baseCurl);

            float leg=left?legL:legR,knee=left?kneeL:kneeR,ankle=left?ankleL:ankleR;
            turn(prefix+"足",-leg,0,0);
            turn(prefix+"足D",-leg,0,0);
            turn(prefix+"ひざ",knee,0,0);
            turn(prefix+"ひざD",knee,0,0);
            turn(prefix+"足首",ankle,0,0);
            turn(prefix+"足首D",ankle,0,0);

            float tips=pace*(2.f*breath+(left?9.5f:3.6f)*twitch+6.f*jump)+spring*11.f;
            float swayHair=pace*2.5f*sin(t*1.92f-.76f)+tilt*.55f+pat*2.6f*sin(elapsed*5.2f);
            turn(left?"EarS_L_A01":"EarS_R_A01",2.3f*spring,0,s*(tips-12.f*rest-7.f*pat));
            turn(left?"EarS_L_A02":"EarS_R_A02",2.8f*sin(t*1.92f-.45f)+3.f*spring,0,s*(tips*.75f-6.f*rest));
            turn(left?"HairS_L_A01":"HairS_R_A01",4.f*spring,-12.f*trail,swayHair+4.f*s*spring);
            turn(left?"HairS_L_A02":"HairS_R_A02",3.f*sin(t*1.92f-.7f)+4.5f*spring,-9.f*trail,swayHair*.8f);
            turn(left?"HairS_L_A03":"HairS_R_A03",2.5f*sin(t*1.92f-1.1f)+3.5f*spring,-6.f*trail,swayHair*.6f);
            turn(left?"Hair_L_A01":"Hair_R_A01",2.5f*spring,-6.f*trail,swayHair*.7f);
            turn(left?"发L":"发R",2.5f*spring,-8.f*trail,swayHair*.8f);
            turn(left?"发L2":"发R2",2.f*sin(t*1.92f-.8f)+2.5f*spring,-6.f*trail,swayHair*.6f);
            turn(left?"Earl ":"M-Earl ",1.4f*breath+spring*6.f,-trail*5.8f,
                 s*(3.f+tips*.55f+trail*5.4f)-tilt*.35f);
            turn(left?"耳.L":"耳.R",2.3f*spring,0,s*(tips*.82f-rest*9.f-pat*5.5f));
            turn(left?"maoqiu L":"maoqiu R",spring*12.f,trail*-7.5f,-tilt*.68f+s*2.9f*breath);
            turn(left?"maoqiu L2":"maoqiu R2",spring*9.f,trail*-5.f,-tilt*.45f+s*2.2f*sin(t*1.92f-.6f));
            turn(prefix+"Ear1",spring*5.f,0,s*(tips-12.4f*rest-8.f*pat));
            turn(prefix+"Ear2",spring*4.f+1.5f*sin(t*1.92f-.5f),0,s*(tips*.52f-6.5f*rest));
            turn(prefix+"Ear3",spring*3.f+1.2f*sin(t*1.92f-.9f),0,s*(tips*.35f-4.f*rest));
            turn(prefix+"FurA1",1.8f*breath+spring*4.f,-5.f*trail,swayHair*.5f);
            turn(prefix+"FurA2",1.5f*sin(t*1.92f-.6f)+spring*3.f,-4.f*trail,swayHair*.4f);
            if(named.count("Tail1.001")){
                for(int i=1;i<=5;i++){
                    float follow=t*2.1f-.45f*i;
                    string name="Tail"+std::to_string(i)+(left?"":".001");
                    turn(name,1.1f*sin(follow)+3.2f*spring,-4.8f*trail,
                        s*(.95f*cos(follow)+1.6f*spring+3.1f*trail)-swayHair*.24f);
                }
            }
        }
        for(int i:order){
            Bone& b=bones[i];
            b.global=b.parent<0?b.local:bones[b.parent].global*b.local;
            palette[i]=b.global;
        }
        expression=vec3(shut*(1.f-happy*.82f),happy,open);
        transform=translate(mat4(1),vec3(0,jump,0))*rotate(mat4(1),radians(spin),vec3(0,1,0))
                  *scale(mat4(1),vec3(1,vertical,1))*fit;
    }
};
