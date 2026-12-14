#pragma once
#include "pmx.hpp"
#include <functional>

// Both backends consume exactly the same draw list, transforms, expression
// weights, lighting, per-material classification and action clock.
struct Stage {
    struct Packet {
        Draw* mesh;
        mat4 model;
        int first,count,prop,kind,boneBase;
        GLuint texture;
        vec4 diffuse;
        float cutoff;
        bool hero,cast;
    };
    GpuAssets* gpu;
    std::function<Bytes(const string&)> readAsset;
    std::unique_ptr<Model> island,butterfly;
    int loadedPlace=-1;
    static constexpr int sceneCount=5;
    mat4 boat{1},vp{1},sunVP{1};
    std::unique_ptr<Model> figure;
    std::unique_ptr<Pmx> avatar;
    vector<Packet> packets;
    vector<mat4> bones;
    int lighting=0;
    vec3 eye{0},dir{0},expression{0},skyTop{0},haze{0},lightColor{0};
    float jump=0,elapsed=0;
    int sw=0,sh=0,resolution=0;
    explicit Stage(GpuAssets* gpu=nullptr):gpu(gpu){}
    virtual ~Stage()=default;
    bool economy=false;
    int place=0;
    bool outlines=true;
    float lightAngle=0;
    vec2 pan{0};
    float start=-10;
    int action=-1;
    bool custom=false;
    virtual void frame(int w,int h,float t,float yaw,float pitch,float zoom,int theme,bool full,int trigger)=0;
    virtual bool snapshot(int w,int h,int iw,int ih,const unsigned char* data)=0;
    static ivec2 crop(int w,int h,int iw,int ih){
        float fit=std::max(float(w)/iw,float(h)/ih);
        return max(ivec2(0),ivec2((iw-w/fit)*.5f,(ih-h/fit)*.5f));
    }
    virtual void change(Bytes data,bool user,int variant=0){
        auto fresh=std::make_unique<Model>(gpu);
        if(data.size()>=4 && !memcmp(data.data(),"MPK",3)){
            auto next=std::make_unique<Pmx>(gpu);
            next->load(data,variant);
            fresh->titles={"Idle","Wave","Jump","Spin","Nap","Pet","Butterfly"};
            fresh->durations={4,2.02f,1.35f,1.7f,4.1f,1.78f,4.7f};
            avatar.swap(next);
        }else{
            fresh->load(std::move(data),user);
            avatar.reset();
        }
        figure.swap(fresh);custom=user;action=-1;
    }
    bool bloomOn()const{return !economy && place!=2 && (lighting!=0||place!=0);}
    bool reflections()const{return !economy && (place==1 || place==3);}
    float waterY()const{return place==1?-.255f:-.431f;}
    int rw()const{return std::max(1,sw/3);}
    int rh()const{return std::max(1,sh/3);}
    bool patting()const{return action==5 && (avatar||!custom);}
    void loadScenery(){
        if(loadedPlace==place)return;
        static const char* files[sceneCount]={"island.glb","bay.glb",nullptr,"moon.glb","farm.glb"};
        require(place>=0 && place<sceneCount,"unknown scene");
        packets.clear();
        island.reset();
        loadedPlace=-1;
        if(const char* path=files[place]){
            auto scenery=std::make_unique<Model>(gpu);
            scenery->load(readAsset(path),false);
            island=std::move(scenery);
        }
        loadedPlace=place;
    }
    void gather(Model& m,const mat4& transform,bool hero){
        int last=-1,base=-1,prop=0;
        bool cast=true;
        mat4 local(1);
        for(auto& ptr:m.batches){
            auto& batch=*ptr;
            int i=batch.node;
            if(i!=last){
                auto& n=m.doc->nodes[i];
                string name=!hero&&n.name?n.name:"";
                if(!hero){
                    if(name=="BayMoon" && lighting!=2)continue;
                }
                cast=name!="BayMoon"&&name!="BayFar"&&name!="LunaArch"&&name!="LunaBanks"&&
                     name!="LunaSkyLights"&&name!="LunaStars"&&name!="Hills"&&name!="FarmFar";
                prop=name=="Grass"?1:((name=="Trees"||name=="Hedges")?2:
                         (name.find("Glow")==0?3:(name=="Water"?4:0)));
                if(name=="BayGlow"||name=="LunaFire")prop=3;
                if(name=="BayMoon")prop=5;
                if(name=="BayStars"||name=="LunaStars"||name=="LunaSkyLights")prop=6;
                if(name=="LunaSkiff")prop=7;
                if(name=="LunaArch")prop=8;
                if(name=="LunaBanks")prop=9;
                if(name=="FarmCrop")prop=10;
                if(name=="FarmFlowers")prop=11;
                local=(name=="LunaSkiff"||name=="LunaFire")?boat:transform;
                base=-1;
                if(n.skin){
                    auto b=m.palette(n.skin);
                    base=int(bones.size());
                    require(base+b.size()<=16384,"palette size");
                    bones.insert(bones.end(),b.begin(),b.end());
                }else local*=m.world[i];
                if(name=="FarmBlades")local=rotate(local,-clockTime*.36f,vec3(0,0,1));
                last=i;
            }
            packets.push_back({&batch,local,0,batch.count,prop,0,base,batch.texture,
                               vec4(1),batch.alphaCut,hero,cast});
        }
    }
    float clockTime=0;
    void visitHand(const mat4& model){
        // The butterfly is an independent mesh, with two hinges along its back.
        if(!butterfly){
            auto asset=std::make_unique<Model>(gpu);
            asset->load(readAsset("butterfly.glb"),false);
            butterfly=std::move(asset);
        }
        vec3 tip(1.07f,1.65f,.195f);
        if(avatar)tip=avatar->perch();
        else for(int i:figure->order){
            auto name=figure->doc->nodes[i].name;
            if(name&&std::strcmp(name,"Arm1")==0){
                tip=vec3(figure->world[i]*vec4(.335f,-.408f,.069f,1)) + vec3(.0,.074f,0);
                break;
            }
        }
        float t=elapsed;
        float land=smoothstep(.09f,1.572f,t),leave=smoothstep(3.17f,4.7f,t);
        float flying=1.f-land+leave;
        vec3 start(-1.39f,3.06f,1.18f),end(-1.24f,4.08f,.62f);
        vec3 p=mix(mix(start,tip,land),end,leave);
        p+=vec3(.196f*sin(8*t),1.28f+.109f*cos(t*11),.23f+.19f*sin(9*t))*sin(3.14159f*land);
        p+=vec3(.247f*cos(t*5),1.12f+.138f*sin(t*13),.405f)*sin(3.14159f*leave);
        float tilt=.39f*cos(6.4f*t)*flying+.193f;
        float flap=.477f+.549f*sin(22.48f*t)*flying+.161f*cos(5.72f*t);
        float size=1.134f*smoothstep(0.f,.31f,t)*(1-smoothstep(4.15f,4.69f,t));
        if(size<.015f)return;
        mat4 tr=translate(model,p);
        tr=rotate(tr,tilt,vec3(0,0,1));
        tr=rotate(tr,-.232f+.45f*flying*sin(t*4.12f),vec3(0,1,0));
        tr=scale(tr,vec3(size));
        for(auto& part:butterfly->batches){
            const char* name=butterfly->doc->nodes[part->node].name;
            mat4 pose=tr*butterfly->world[part->node];
            if(name && !std::strncmp(name,"Wing",4)){
                float side=name[4]=='-'?-1.f:1.f;
                pose=rotate(pose,flap*side,vec3(0,1,0));
            }
            packets.push_back({part.get(),pose,0,part->count,12,0,-1,0,vec4(1),0,false,true});
        }
    }
    void prepare(int w,int h,float t,float yaw,float pitch,float zoom,int theme,bool full,int trigger){
        require(figure&&w>0&&h>0,"frame dimensions");
        loadScenery();
        clockTime=t;
        auto& f=*figure;
        if(trigger>=0){start=t;action=trigger;}
        elapsed=t-start;
        if(action>=int(f.durations.size())|| (action>=0 && elapsed>=f.durations[action]))action=-1;
        int clip=action<0?f.idle:action;
        float local=action<0&&!f.durations.empty()?fmod(t,std::max(.001f,f.durations[clip])):elapsed;
        float fade=action<0?1.f:clamp(std::min(local,f.durations[clip]-local)*10.f,0.f,1.f);
        if(avatar)avatar->animate(action,elapsed,t);
        else f.animate(clip,local,fade);
        float aspect=float(w)/h;
        bool landscape=aspect>1.16f;
        bool centered=full||landscape;
        // Reserve the swept radius of long accessories even when looking head-on.
        // A fixed minimum avoids a pulsing field of view during spins.
        float minWidth=avatar?std::max(3.78f,avatar->radius*2.2f):3.78f;
        float height=std::max(centered?7.1f:8.21f,minWidth/aspect)/zoom;
        float lift=(centered?1.67f:.815f)+std::max(0.f,1.f-1.f/zoom)*(centered?1.29f:2.185f);
        // Rotate the camera in elevation so the shoes stay planted.
        float offset=sin(yaw)*.61f;
        eye=vec3(offset,lift+1.54f+14.f*sin(pitch),14.f*cos(pitch));
        auto projection=perspective(2.f*atan(height/28.f),aspect,.15f,75.f);
        if(!full&&landscape)projection[2][0]=.388f;
        projection[2][0]-=2.f*pan.x;
        projection[2][1]+=2.f*pan.y;
        vp=projection*lookAt(eye,vec3(0,lift,0),vec3(0,1,0));
        vec3 top[]={{.205,.667,.951},{.661,.433,.714},{.039,.123,.337}};
        vec3 horizon[]={{.907,.973,.898},{1,.818,.568},{.156,.602,.794}};
        vec3 light[]={{1,.982,.962},{1.071,.812,.744},{.378,.568,.698}};
        vec3 sun[]={{-.58,.91,.41},{-.767,.473,.32},{-.77,.81,-.31}};
        theme=clamp(theme,0,2);lighting=theme;
        dir=mat3(rotate(mat4(1),lightAngle,vec3(0,1,0)))*normalize(sun[theme]);
        sunVP=ortho(-5.85f,5.85f,-5.85f,5.85f,.1f,39.f)*lookAt(dir*16.f,vec3(0),vec3(0,1,0));
        boat=mat4(1);
        if(place==3){
            boat=translate(boat,vec3(.024f*sin(.757f*t),.032f*sin(1.53f*t),0));
            boat=rotate(boat,.0171f*sin(1.86f*t+.437f),vec3(0,0,1));
            boat=rotate(boat,.012f*sin(1.033f*t),vec3(1,0,0));
        }
        mat4 model=rotate(boat,yaw,vec3(0,1,0));
        if(f.durations.empty())model=scale(model,vec3(1,1+.012f*sin(3*t),1));
        skyTop=top[theme];haze=horizon[theme];lightColor=light[theme];
        jump=avatar?avatar->jump:std::max(0.f,f.world[0][3].y);
        packets.clear();bones.clear();expression=vec3(0);
        if(island)gather(*island,mat4(1),false);
        if(avatar){
            int base=bones.size();
            bones.insert(bones.end(),avatar->palette.begin(),avatar->palette.end());
            expression=avatar->expression;
            for(auto& section:avatar->sections){
                if(section.diffuse.a<.02f)continue;
                packets.push_back({&avatar->geometry,model*avatar->transform,
                    section.start,section.count,0,section.type,base,section.texture,
                    section.diffuse,.07f,true,true});
            }
        }else gather(f,model*f.fit,true);
        if(action==6&&(avatar||!custom))visitHand(model);
        resolution=economy?512:1024;
        // Limit transient memory on high-DPI and scrolling home screens.
        float factor=std::min(1.f,sqrt((economy?849000.f:2270000.f)/(float(w)*h)));
        sw=std::max(1,int(w*factor+.5f));sh=std::max(1,int(h*factor+.5f));
    }
};
