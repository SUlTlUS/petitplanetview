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
        int budget=512;
        for(int i=0;i<int(morphs.size());i++){
            auto& name=morphs[i].name;
            if(name=="まばたき")expand(i,blink,1,0,budget);
            if(name=="笑い")expand(i,smile,1,0,budget);
            if(name=="あ")expand(i,mouth,1,0,budget);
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
        float breath=sin(t*2.57f),gaze=sin(t*1.06f);
        float nod=2.f*breath,look=5.5f*gaze,tilt=2.1f*sin(t*1.57f);
        float lean=1.16f*gaze,arms=1.5f*breath,wave=0,elbow=0,wrist=0,spin=0;
        float curled=1.f,leg=0.f;
        // A brief glance and an ear twitch break the idle cycle.
        float idle=fmod(t,11.f);
        float attention=(smoothstep(4.2f,4.8f,idle)-smoothstep(5.95f,6.7f,idle));
        if(action<0){
            look+=10.f*attention;
            tilt+=6.f*attention;
            nod-=3.f*attention;
        }
        jump=0;float vertical=1.f+.006f*breath;
        float shut=1-smoothstep(.02f,.119f,abs(fmod(t,3.23f)-1.54f));
        float happy=0,open=0,pat=0,rest=0,reach=0,offer=0;
        auto ease=[&](float a,float b){return smoothstep(a,b,elapsed);};
        if(action==1){
            float f=ease(0,.395f)*(1-ease(1.57f,2.02f));
            tilt+=f*9;lean+=f*4;curled=1.f-f;
            wave=f*(72+6*sin(elapsed*11));elbow=f*(53+11*sin(elapsed*11));
            wrist=15*f*sin(elapsed*11);open=f*.38f;
        }else if(action==2){
            float u=clamp((elapsed-.19f)/.67f,0.f,1.f);
            jump=2.17f*u*(1-u);
            float f=ease(.115f,.4f)*(1-ease(.79f,1.12f));
            arms+=f*105;nod-=f*6;open=f*.62f;happy=f;leg=jump*42;curled=1.f-f;
            vertical-=.069f*(ease(0,.145f)-ease(.145f,.27f))+.07f*(ease(.81f,.94f)-ease(.94f,1.14f));
        }else if(action==3){
            float f=ease(0,.38f)*(1-ease(1.21f,1.65f));
            arms+=46*f;leg=16*f;curled=1.f-.7f*f;spin=360*ease(.11f,1.49f)-19*(ease(0,.18f)-ease(.18f,.47f));
            jump=.145f*f;tilt-=7*f;
        }else if(action==4){
            float f=ease(0,.65f)*(1-ease(3.43f,4.1f));
            tilt-=15*f;nod+=f*(13-3*breath);shut=mix(shut,1.f,f);
            lean-=5*f;look*=1-f;vertical-=.039f*f;rest=f;
        }else if(action==5){
            pat=ease(0,.31f)*(1-ease(1.38f,1.78f));
            happy=pat;open=pat*.26f;
            nod-=pat*(5.5f+2.9f*cos(elapsed*9.54f));
            tilt+=pat*9.15f*sin(elapsed*8.44f-.311f);
            lean+=pat*2.78f*sin(elapsed*8.44f-.73f);
            vertical-=.027f*pat;arms+=pat*7.3f;
        }else if(action==6){
            reach=ease(.33f,1.24f)*(1-ease(3.52f,4.44f));
            offer=reach*(1-ease(2.983f,3.75f));
            float focus=ease(0,.486f)*(1-ease(3.946f,4.7f));
            float release=ease(3.052f,3.51f)*(1-ease(3.58f,4.38f));
            look=mix(look,-14.f+38.f*ease(.24f,1.36f)+7*release-42.f*ease(3.49f,4.36f),focus);
            nod=mix(nod,-10.f+22*offer-6*release,focus);
            tilt+=7.13f*offer-3.8f*release;
            lean-=3.87f*focus;wave=47.f*reach+release*15.f;
            elbow=reach*36.f;wrist=-reach*7.f+release*13.f;
            curled=1.f-.64f*reach;open=.215f*focus;
            happy=.97f*(ease(2.19f,2.55f)-ease(2.74f,3.02f));
        }
        turn("頭",nod,look,tilt);turn("上半身",0,1.9f*gaze,lean);
        // A single eartip twitch during a glance. Jump and landing vary the
        // sign of an exponentially damped impulse, keeping secondary motion
        // continuous independent of the frame rate.
        float twitch=action<0?sin(17.f*(idle-4.32f))*
            (smoothstep(4.32f,4.46f,idle)-smoothstep(4.61f,4.97f,idle)):0;
        auto impulse=[&](float start){
            float u=std::max(0.f,elapsed-start);
            return std::exp(-6.2f*u)*sin(u*18.6f);
        };
        float spring=action==2?(impulse(.157f)-impulse(.839f))*(1-ease(1.24f,1.35f)):0.f;
        float trail=action==3?(ease(.12f,.69f)-ease(.92f,1.59f)):0.f;
        float pace=1.f-rest*.84f;
        float wag=pace*(16.f*sin(t*3)+pat*12.f*sin(12.3f*elapsed));
        turn("Tail",0,wag,0);
        turn("Tail_B_A01_1",spring*8,wag,0);
        turn("Tail_B_A02_1",3*breath,7*pace*sin(t*3-.46f),0);
        turn("Tail_B_A03_1",2*breath,5*pace*sin(t*3-.86f),0);
        turn("lingdang",2.3f*breath+spring*17,0,-tilt*.61f+trail*11.f);
        turn("前发",1.5f*breath+spring*5,0,0);
        turn("发up",0,gaze*2,0);
        for(int s:{-1,1}){
            string prefix=s==1?"左":"右";
            turn(prefix+"腕",-8,-s*(11.f+(s>0?wave*.185f+11.f*reach:0)),s*(-46+arms+(s>0?wave:0)));
            turn(prefix+"ひじ",0,-s*13,s*(s>0?elbow:0));
            float relax=s>0?curled:(action==1?1.f:curled);
            turn(prefix+"手首",s>0?-wave*.57f+35.f*reach:0,s*8,s*((s>0?wrist:0)-6.f*relax));
            for(const string finger:{"人指","中指","小指","薬指"}){
                float curl=relax;
                if(action==6)curl=s<0?1.f:(finger=="人指"?1.f-reach:1.f-.25f*reach);
                turn(prefix+finger+"１",0,0,-s*23*curl);
                turn(prefix+finger+"２",0,0,-s*36*curl);
                turn(prefix+finger+"３",0,0,-s*14*curl);
            }
            turn(prefix+"親指１",0,14*s*relax,-s*9*relax);
            if(s<0){
                turn(prefix+"足",-leg*.49f,0,0);
                turn(prefix+"足D",-leg*.49f,0,0);
                turn(prefix+"ひざ",leg*1.7f,0,0);
                turn(prefix+"ひざD",leg*1.7f,0,0);
            }
            float tips=pace*(1.8f*breath+(s>0?9.f:3.4f)*twitch+6*jump)+spring*11.f;
            float sway=pace*2.24f*sin(t*2.57f-.76f)+tilt*.52f+pat*2.53f*sin(elapsed*8.44f);
            turn(s>0?"EarS_L_A01":"EarS_R_A01",2.3f*spring,0,s*(tips-12.f*rest-7.f*pat));
            turn(s>0?"HairS_L_A01":"HairS_R_A01",4.f*spring,-12.f*trail,sway+4.f*s*spring);
            turn(s>0?"Earl ":"M-Earl ",1.32f*breath+spring*6,-trail*5.8f,
                 s*(2.92f+tips*.52f+trail*5.4f)-tilt*.34f);
            turn(s>0?"耳.L":"耳.R",2.3f*spring,0,s*(tips*.81f-rest*9.f-pat*5.f));
            turn(s>0?"maoqiu L":"maoqiu R",spring*12,trail*-7.5f,-tilt*.68f+s*2.9f*breath);
            turn(prefix+"Ear1",spring*5.f,0,s*(tips-12.4f*rest-8.f*pat));
            turn(prefix+"Ear2",spring*4.f,0,s*(tips*.45f-6.5f*rest));
            // Paired chains share the base movement with a phase lag at the ends.
            if(named.count("Tail1.001")){
                for(int i=1;i<=5;i++){
                    float follow=t*2.57f-.41f*i;
                    string name="Tail"+std::to_string(i)+(s>0?"":".001");
                    turn(name,.91f*sin(follow)+3.16f*spring,-4.81f*trail,
                        s*(.85f*cos(follow)+1.51f*spring+3.06f*trail)-sway*.23f);
                }
            }
        }
        for(int i:order){
            Bone& b=bones[i];
            b.global=b.parent<0?b.local:bones[b.parent].global*b.local;
            palette[i]=b.global;
        }
        expression=vec3(shut*(1-happy),happy,open);
        transform=translate(mat4(1),vec3(0,jump,0))*rotate(mat4(1),radians(spin),vec3(0,1,0))
                  *scale(mat4(1),vec3(1,vertical,1))*fit;
    }
};
