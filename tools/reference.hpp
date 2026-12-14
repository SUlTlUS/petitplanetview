#pragma once
#include <cstdio>
#include <fstream>
#include <iostream>
static Bytes file(const string& path){
    std::ifstream input(path,std::ios::binary);
    require(input.good(),"cannot open test input");
    return Bytes(std::istreambuf_iterator<char>(input),{});
}
template<class T>
static void choose(T& renderer,const string& path,bool custom){
    size_t split=path.rfind(".mpk#");
    if(split==string::npos)renderer.change(file(path),custom);
    else renderer.change(file(path.substr(0,split+4)),true,std::stoi(path.substr(split+5)));
}
static void dimensions(int& w,int& h){
    w=540;h=1080;
    if(getenv("SIZE"))require(sscanf(getenv("SIZE"),"%dx%d",&w,&h)==2&&w>0&&h>0&&w<=4096&&h<=4096,"dimensions");
}
template<class T,class Capture>
static void runFrames(T& r,int argc,char** argv,int w,int h,Capture capture){
    if(!std::strcmp(argv[1],"--sequence")){
        // Same camera and timestamps for both APIs, including render target
        // reallocation, landscape, action playback and changing models.
        for(int i=2;i<argc;i++){
            string path=argv[i];
            choose(r,path,path.find(".mpk")!=string::npos);
            for(int place=0;place<Stage::sceneCount;place++)for(int theme=0;theme<3;theme++){
                int seq=place*3+theme;
                r.place=place;r.lightAngle=.194f*(theme-1);
                r.outlines=(seq%3)!=0;r.economy=(seq%4)==1;
                r.pan=seq==7?vec2(-.089f,.046f):vec2(0);
                r.action=seq%7;r.start=0;
                const bool wide=seq==5;
                int cw=wide?360:180,ch=wide?180:360;
                float yaw=seq==6?1.57f:(seq==9?-1.12f:-.165f);
                float zoom=seq==7?1.29f:1;
                float clock=seq%7==6?1.84f:seq==5?.534f:.663f;
                r.frame(cw,ch,clock,yaw,.048f,zoom,theme,seq%4!=0,-1);
                capture(cw,ch);
            }
            std::cerr<<"Compared "<<Stage::sceneCount*3<<" configurations for "<<path<<"\n";
        }
        return;
    }
    choose(r,argv[1],argc>8 && atoi(argv[8])!=0);
    int theme=atoi(argv[2]),clip=atoi(argv[3]);
    r.start=0;r.action=clip;
    if(getenv("PLACE"))r.place=atoi(getenv("PLACE"));
    if(getenv("EMPTY"))r.figure->batches.clear();
    if(getenv("ECO"))r.economy=true;
    if(getenv("NO_OUTLINE"))r.outlines=false;
    if(getenv("SUN"))r.lightAngle=atof(getenv("SUN"));
    if(getenv("PAN_X"))r.pan.x=atof(getenv("PAN_X"));
    if(getenv("PAN_Y"))r.pan.y=atof(getenv("PAN_Y"));
    int frames=argc>9?atoi(argv[9]):1;
    bool demo=getenv("DEMO");
    if(demo)r.action=-1;
    for(int i=0;i<frames;i++){
        float u=i/float(std::max(1,frames-1));
        float yaw=atof(argv[5])+(demo?.318f*sin((u-.5f)*3.14f):0);
        r.frame(w,h,atof(argv[4])+i/24.f,yaw,getenv("PITCH")?atof(getenv("PITCH")):0,
                atof(argv[6]),theme,atoi(argv[7]),demo&&i==22?clip:-1);
        capture(w,h);
    }
}
