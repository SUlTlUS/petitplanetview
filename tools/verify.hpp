// Host-only regression suite. Use the renderer's coverage mask rather than
// matching a GPU-specific reference image or relying on an animated sky.
#include <set>
#include <iostream>
static void verify(Renderer& r,int w,int h,int num,char **names){
    int frames=0;
    for(int i=0;i<num;i++){
        const std::string name=names[i];
        choose(r,name,name.find(".mpk")!=std::string::npos);
        require(r.figure->durations.size()>=7,"expected idle and six gestures");
        std::set<uint64_t> settings;
        auto sample=[&](float time,bool full,float yaw,float zoom){
            r.frame(w,h,time,yaw,.017f,zoom,r.lighting,full,-1);
            auto& s=r.scene;
            s.bind();
            Bytes rgba(s.width*s.height*4);
            glReadPixels(0,0,s.width,s.height,GL_RGBA,GL_UNSIGNED_BYTE,rgba.data());
            glBindFramebuffer(GL_FRAMEBUFFER,0);
            require(glGetError()==GL_NO_ERROR,"render error");
            int body=0,edge=0;
            uint64_t hash=1469598103934665603ULL;
            for(int y=0;y<s.height;y++)for(int x=0;x<s.width;x++){
                size_t k=(y*s.width+x)*4;
                if(rgba[k+3]>220){
                    body++;
                    if(x==0||y==0||x+1==s.width||y+1==s.height)edge++;
                }
                for(int c=0;c<4;c++)hash=(hash^rgba[k+c])*1099511628211ULL;
            }
            ++frames;
            require(body>s.width*s.height*.02f && body<s.width*s.height*.629f,"missing or oversized avatar");
            if(edge)std::cerr<<"edge pixels "<<edge<<" frame "<<frames<<" action "<<r.action<<" place "<<r.place<<" yaw "<<yaw<<" t "<<time<<"\n";
            require(edge==0,"cropped avatar");
            return hash;
        };
        for(int p=0;p<Stage::sceneCount;p++)for(int t=0;t<3;t++){
            r.place=p;r.lighting=t;r.economy=(p+t)%2==0;
            r.action=-1;r.outlines=(p+t)%3!=0;r.lightAngle=(t-1)*.34f;
            settings.insert(sample(.43f,true,-.13f,1));
        }
        require(settings.size()==Stage::sceneCount*3,"duplicate lighting or environment");
        r.place=2;r.lighting=0;r.outlines=true;r.lightAngle=0;
        r.economy=false;
        auto idle=sample(.543f,true,-.067f,1);
        std::set<uint64_t> poses{idle};
        for(int clip=1;clip<7;clip++){
            r.start=0;r.action=clip;
            poses.insert(sample(.543f,true,-.067f,1));
            require(r.action==clip,"trigger");
            sample(6,false,1.165f,1);
            require(r.action==-1,"did not return to idle");
        }
        require(poses.size()==7,"indistinguishable poses");
        require(sample(.26f,true,-.067f,1)!=sample(1.84f,true,-.067f,1),"static idle");
        for(int k=0;k<20;k++)sample(.17f*k,true,k*.31415927f,1);
        r.action=3;r.start=0;
        for(int k=0;k<21;k++)sample(.081f*k,true,-.111f,1);
        r.action=6;r.start=0;r.place=4;
        for(int k=0;k<19;k++){
            sample(.15f+.25f*k,true,-.425f+.05f*k,1);
            int butterfly=0;
            for(const auto& packet:r.packets)if(packet.prop==12)butterfly++;
            require(butterfly==3,"missing body or wing");
        }
        sample(5.1f,true,-.11f,1);
        require(r.action==-1,"gesture never finished");
        for(const auto& packet:r.packets)require(packet.prop!=12,"stale butterfly");
        r.action=-1;
        r.pan=vec2(.06f,-.023f);sample(.54f,true,.82f,.89f);r.pan=vec2(0);
        std::cerr<<"OK "<<name<<" "<<settings.size()<<" environments, 7 poses, idle recovery, 360-degree orbit, spin, flight, motion & pan\n";
    }
    std::cerr<<"OK "<<num<<" models / "<<frames<<" frames, no GL errors\n";
}
