#include "vk_renderer.hpp"
#include "reference.hpp"
int main(int argc,char** argv) try{
    require(argc>=8 || (argc>2&&!strcmp(argv[1],"--sequence")),"vkcheck MODEL THEME ACTION TIME YAW ZOOM FULL [CUSTOM] [FRAMES]");
    vkmeadow::VulkanRenderer r;
    r.init(nullptr,[](const string& p){return file("app/src/main/assets/"+p);});
    std::cerr<<"Vulkan "<<r.props.deviceName<<"\n";
    int w,h;dimensions(w,h);
    runFrames(r,argc,argv,w,h,[&](int w,int h){
        require(r.readback.bytes==w*h*4,"readback size");
        fwrite(r.readback.data,1,r.readback.bytes,stdout);
    });
    return 0;
}catch(const std::exception& error){
    fprintf(stderr,"Error: %s\n",error.what());return 1;
}
