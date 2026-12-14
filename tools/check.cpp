#include <EGL/egl.h>
#include "render.hpp"
#include "reference.hpp"
#include "verify.hpp"
int main(int argc,char** argv) try {
    bool test=argc>2 && !strcmp(argv[1],"--verify");
    if(!test && argc<8 && !(argc>2&&!strcmp(argv[1],"--sequence"))){fprintf(stderr,"check MODEL THEME ACTION TIME YAW ZOOM FULL [CUSTOM] [FRAMES]\n");return 2;}
    EGLDisplay d=eglGetDisplay(EGL_DEFAULT_DISPLAY);
    require(eglInitialize(d,nullptr,nullptr),"init");
    EGLConfig cfg;EGLint count;
    EGLint attrs[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,0x40,EGL_RED_SIZE,8,EGL_BLUE_SIZE,8,EGL_GREEN_SIZE,8,EGL_DEPTH_SIZE,24,EGL_SAMPLES,0,EGL_NONE};
    require(eglChooseConfig(d,attrs,&cfg,1,&count)&&count,"config");
    int w,h;dimensions(w,h);
    if(!strcmp(argv[1],"--sequence"))w=h=360;
    EGLint dims[]={EGL_WIDTH,w,EGL_HEIGHT,h,EGL_NONE};
    EGLSurface s=eglCreatePbufferSurface(d,cfg,dims);
    require(s!=EGL_NO_SURFACE,"surface");
    EGLint api[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
    auto c=eglCreateContext(d,cfg,EGL_NO_CONTEXT,api);
    require(eglMakeCurrent(d,s,s,c),"bind");
    {
        Renderer r;
        r.readAsset=[](const string& path){return file("app/src/main/assets/"+path);};
        if(test)verify(r,w,h,argc-2,argv+2);
        else runFrames(r,argc,argv,w,h,[](int w,int h){
            Bytes data(w*h*4);
            glReadPixels(0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,data.data());
            require(!glGetError(),"GL error");
            for(int j=h-1;j>=0;j--)fwrite(&data[j*w*4],4,w,stdout);
        });
    }
    eglMakeCurrent(d,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
    eglDestroyContext(d,c);
    eglDestroySurface(d,s);
    eglTerminate(d);
    return 0;
}catch(const std::exception& error){
    fprintf(stderr,"Error: %s\n",error.what());
    return 1;
}
