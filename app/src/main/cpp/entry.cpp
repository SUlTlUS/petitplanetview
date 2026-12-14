#include "render.hpp"
#include "vk_renderer.hpp"
#include <android/native_window_jni.h>
#include <android/asset_manager_jni.h>
#include <android/log.h>
#include <jni.h>
#include <fstream>
#include <utility>

static void report(JNIEnv* env,const std::exception& e){
    __android_log_print(ANDROID_LOG_ERROR,"Meadow","%s",e.what());
    env->ThrowNew(env->FindClass("java/lang/IllegalArgumentException"),e.what());
}
static Bytes asset(AAssetManager* m,const char* filename){
    std::unique_ptr<AAsset,decltype(&AAsset_close)> a(AAssetManager_open(m,filename,AASSET_MODE_BUFFER),AAsset_close);
    require(a!=nullptr,"asset");
    auto size=AAsset_getLength(a.get());
    Bytes bytes(size);require(AAsset_read(a.get(),bytes.data(),size)==size,"read asset");
    return bytes;
}
static Bytes readFile(const string& path){
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    auto size=in.tellg();require(size>0 && size<=(65<<20),"file");
    Bytes data(size);
    in.seekg(0);
    require(bool(in.read((char*)data.data(),size)),"file read");
    return data;
}
extern "C" JNIEXPORT jlong JNICALL Java_meadow_isle_Scene_create(JNIEnv* env,jclass,jobject assets,jobject surface){
    try{
        std::unique_ptr<Stage> stage;
        // Scene.assets retains the Java manager for this renderer's lifetime.
        auto manager=AAssetManager_fromJava(env,assets);
        require(manager,"asset manager");
        auto read=[manager](const string& name){return asset(manager,name.c_str());};
        if(surface){
            auto vk=std::make_unique<vkmeadow::VulkanRenderer>();
            vkmeadow::ShaderFile reader=read;
            auto window=ANativeWindow_fromSurface(env,surface);
            require(window,"Android window");
            // Device owns the ANativeWindow reference even during failed initialization.
            vk->init(window,reader);
            __android_log_print(ANDROID_LOG_INFO,"Meadow","Vulkan device %s",vk->props.deviceName);
            stage=std::move(vk);
        }else{
            stage=std::make_unique<Renderer>();
            stage->readAsset=read;
        }
        return reinterpret_cast<jlong>(stage.release());
    }catch(const std::exception& e){report(env,e);return 0;}
}
extern "C" JNIEXPORT jboolean JNICALL Java_meadow_isle_Scene_prime(JNIEnv* env,jclass,jlong ptr,jint w,jint h,jint place,jint theme){
    try{
        auto r=reinterpret_cast<Stage*>(ptr);
        if(place<0||place>=Stage::sceneCount||theme<0||theme>=3||w<1||h<1)return false;
        auto bytes=r->readAsset("stills/"+std::to_string(place)+"-"+std::to_string(theme)+".jpg");
        int width=0,height=0,bands;
        std::unique_ptr<stbi_uc,decltype(&stbi_image_free)> image(
            stbi_load_from_memory(bytes.data(),bytes.size(),&width,&height,&bands,4),stbi_image_free);
        if(!image)return false;
        return r->snapshot(w,h,width,height,image.get());
    }catch(const std::exception& e){report(env,e);return false;}
}
extern "C" JNIEXPORT jobjectArray JNICALL Java_meadow_isle_Scene_select(JNIEnv* env,jclass,jlong ptr,jstring name,jboolean local,jint variant){
    auto r=reinterpret_cast<Stage*>(ptr);
    try{
        const char* chars=env->GetStringUTFChars(name,nullptr);
        if(!chars)return nullptr;
        string path(chars);env->ReleaseStringUTFChars(name,chars);
        r->change(local?readFile(path):r->readAsset(path),local,variant);
        auto& names=r->figure->titles;
        auto out=env->NewObjectArray(names.size(),env->FindClass("[B"),nullptr);
        for(size_t i=0;i<names.size();i++){
            auto str=env->NewByteArray(names[i].size());
            env->SetByteArrayRegion(str,0,names[i].size(),(const jbyte*)names[i].data());
            env->SetObjectArrayElement(out,i,str);env->DeleteLocalRef(str);
        }
        return out;
    }catch(const std::exception& e){report(env,e);return nullptr;}
}
extern "C" JNIEXPORT void JNICALL Java_meadow_isle_Scene_frame(JNIEnv* env,jclass,jlong ptr,jint w,jint h,jfloat t,jfloat yaw,jfloat pitch,jfloat zoom,jint theme,jboolean full,jint trigger,jboolean economy,jint place,jboolean outlines,jfloat sun,jfloat panX,jfloat panY){
    auto r=reinterpret_cast<Stage*>(ptr);
    try{
        r->economy=economy;
        r->place=glm::clamp(int(place),0,Stage::sceneCount-1);
        r->outlines=outlines;
        r->lightAngle=sun;
        r->pan=vec2(panX,panY);
        r->frame(w,h,t,yaw,pitch,zoom,theme,full,trigger);
    }catch(const std::exception& e){report(env,e);}
}
extern "C" JNIEXPORT void JNICALL Java_meadow_isle_Scene_release(JNIEnv*,jclass,jlong ptr){
    delete reinterpret_cast<Stage*>(ptr);
}
