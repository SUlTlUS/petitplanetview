#pragma once
#ifdef __ANDROID__
#define VK_USE_PLATFORM_ANDROID_KHR
#include <android/native_window.h>
#endif
#include <vulkan/vulkan.h>
#include <array>
#include <functional>
#include <limits>
#include "stage.hpp"

namespace vkmeadow {
inline void check(VkResult result,const char* op){
    if(result!=VK_SUCCESS)throw std::runtime_error(string(op)+" returned "+std::to_string(result));
}
struct Buffer {
    VkDevice device{};
    VkBuffer handle{};
    VkDeviceMemory memory{};
    void* data=nullptr;
    Bytes staging;
    bool mapped=false;
    VkDeviceSize bytes=0;
    Buffer()=default;
    Buffer(const Buffer&)=delete;
    void clear(){
        if(mapped)vkUnmapMemory(device,memory);
        if(handle)vkDestroyBuffer(device,handle,nullptr);
        if(memory)vkFreeMemory(device,memory,nullptr);
        handle=VK_NULL_HANDLE;data=nullptr;memory=VK_NULL_HANDLE;bytes=0;
        mapped=false;Bytes().swap(staging);
    }
    ~Buffer(){clear();}
};
struct Image {
    VkDevice device{};
    VkImage handle{};
    VkDeviceMemory memory{};
    VkImageView view{};
    Image()=default;
    Image(const Image&)=delete;
    void clear(){
        if(view)vkDestroyImageView(device,view,nullptr);
        if(handle)vkDestroyImage(device,handle,nullptr);
        if(memory)vkFreeMemory(device,memory,nullptr);
        handle=VK_NULL_HANDLE;view=VK_NULL_HANDLE;memory=VK_NULL_HANDLE;
    }
    ~Image(){clear();}
};
struct Mesh {
    Buffer buffer;
    VkDeviceSize firstIndex=0,morphOffset=0;
};
struct Device : GpuAssets {
    VkInstance instance{};
    VkPhysicalDevice adapter{};
    VkPhysicalDeviceProperties props{};
    VkPhysicalDeviceMemoryProperties memory{};
    VkDevice device{};
    VkQueue queue{};
    uint32_t family=0;
    VkSurfaceKHR surface{};
#ifdef __ANDROID__
    ANativeWindow* window=nullptr;
#endif
    VkCommandPool pool{};
    VkCommandBuffer cmd{};
    VkFence fence{};
    bool submitted=false,indirect=false;
    static constexpr VkFormat rgba=VK_FORMAT_R8G8B8A8_UNORM;
    VkFormat depth{};
    bool linearDepth=false,linearBlit=false;
    std::map<GLuint,Mesh> meshes;
    std::map<GLuint,Image> textures;
    GLuint serial=0;
    Device()=default;
    Device(const Device&)=delete;

    void open(void* target){
        VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
        app.pApplicationName="StarMeadow";app.pEngineName="Meadow";app.apiVersion=VK_API_VERSION_1_0;
        VkInstanceCreateInfo create{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
        create.pApplicationInfo=&app;
#ifdef __ANDROID__
        window=static_cast<ANativeWindow*>(target);
        const char* extensions[]={VK_KHR_SURFACE_EXTENSION_NAME,VK_KHR_ANDROID_SURFACE_EXTENSION_NAME};
        if(window){create.enabledExtensionCount=2;create.ppEnabledExtensionNames=extensions;}
#else
        require(target==nullptr,"host surface");
#endif
        check(vkCreateInstance(&create,nullptr,&instance),"vkCreateInstance");
#ifdef __ANDROID__
        if(window){
            VkAndroidSurfaceCreateInfoKHR ci{VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR};
            ci.window=window;
            check(vkCreateAndroidSurfaceKHR(instance,&ci,nullptr,&surface),"vkCreateAndroidSurfaceKHR");
        }
#endif
        uint32_t count=0;
        check(vkEnumeratePhysicalDevices(instance,&count,nullptr),"enumerate GPUs");
        require(count>0,"no Vulkan GPU");
        vector<VkPhysicalDevice> adapters(count);
        check(vkEnumeratePhysicalDevices(instance,&count,adapters.data()),"GPU list");
        for(auto gpu:adapters){
            uint32_t n=0;vkGetPhysicalDeviceQueueFamilyProperties(gpu,&n,nullptr);
            vector<VkQueueFamilyProperties> queues(n);
            vkGetPhysicalDeviceQueueFamilyProperties(gpu,&n,queues.data());
            for(uint32_t i=0;i<n;i++){
                if(!(queues[i].queueFlags&VK_QUEUE_GRAPHICS_BIT))continue;
                VkBool32 present=VK_TRUE;
                if(surface)check(vkGetPhysicalDeviceSurfaceSupportKHR(gpu,i,surface,&present),"present support");
                if(present){adapter=gpu;family=i;break;}
            }
            if(adapter)break;
        }
        require(adapter!=VK_NULL_HANDLE,"no graphics and present queue");
        vkGetPhysicalDeviceProperties(adapter,&props);
        vkGetPhysicalDeviceMemoryProperties(adapter,&memory);
#ifdef __ANDROID__
        // The emulator's address space service can be unavailable under TCG.
        // Keep a small CPU copy for vkCmdUpdateBuffer on that driver only.
        indirect=std::strstr(props.deviceName,"SwiftShader")!=nullptr;
#else
        indirect=std::getenv("VK_STAGED")!=nullptr;
#endif
        for(auto fmt:{VK_FORMAT_D32_SFLOAT,VK_FORMAT_X8_D24_UNORM_PACK32,VK_FORMAT_D16_UNORM}){
            VkFormatProperties capabilities{};
            vkGetPhysicalDeviceFormatProperties(adapter,fmt,&capabilities);
            auto bits=capabilities.optimalTilingFeatures;
            if((bits&VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT)&&(bits&VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT)){
                depth=fmt;linearDepth=bits&VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;break;
            }
        }
        require(depth!=VK_FORMAT_UNDEFINED,"sampled depth required");
        VkFormatProperties rgbaCaps{};
        vkGetPhysicalDeviceFormatProperties(adapter,rgba,&rgbaCaps);
        VkFormatFeatureFlags needed=VK_FORMAT_FEATURE_BLIT_SRC_BIT|VK_FORMAT_FEATURE_BLIT_DST_BIT|
            VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;
        linearBlit=(rgbaCaps.optimalTilingFeatures&needed)==needed;
        float priority=1;
        VkDeviceQueueCreateInfo q{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
        q.queueFamilyIndex=family;q.queueCount=1;q.pQueuePriorities=&priority;
        VkDeviceCreateInfo dc{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
        dc.queueCreateInfoCount=1;dc.pQueueCreateInfos=&q;
        const char* swap=VK_KHR_SWAPCHAIN_EXTENSION_NAME;
        if(surface){dc.enabledExtensionCount=1;dc.ppEnabledExtensionNames=&swap;}
        check(vkCreateDevice(adapter,&dc,nullptr,&device),"vkCreateDevice");
        vkGetDeviceQueue(device,family,0,&queue);
        VkCommandPoolCreateInfo pc{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
        pc.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;pc.queueFamilyIndex=family;
        check(vkCreateCommandPool(device,&pc,nullptr,&pool),"command pool");
        VkCommandBufferAllocateInfo alloc{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        alloc.commandPool=pool;alloc.commandBufferCount=1;alloc.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        check(vkAllocateCommandBuffers(device,&alloc,&cmd),"command buffer");
        VkFenceCreateInfo fc{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        check(vkCreateFence(device,&fc,nullptr,&fence),"fence");
    }
    void wait(){
        if(!submitted)return;
        check(vkWaitForFences(device,1,&fence,VK_TRUE,4500000000ULL),"frame fence");
        submitted=false;
    }
    void begin(){
        wait();
        check(vkResetCommandBuffer(cmd,0),"reset command buffer");
        VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        bi.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        check(vkBeginCommandBuffer(cmd,&bi),"begin frame");
    }
    void submit(VkSemaphore acquired={},VkSemaphore finished={},
                VkPipelineStageFlags stage=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT){
        check(vkEndCommandBuffer(cmd),"end frame");
        VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
        if(acquired){
            submit.waitSemaphoreCount=1;submit.pWaitSemaphores=&acquired;submit.pWaitDstStageMask=&stage;
        }
        if(finished){submit.signalSemaphoreCount=1;submit.pSignalSemaphores=&finished;}
        submit.commandBufferCount=1;submit.pCommandBuffers=&cmd;
        check(vkResetFences(device,1,&fence),"reset fence");
        check(vkQueueSubmit(queue,1,&submit,fence),"submit");
        submitted=true;
    }
    uint32_t heap(uint32_t bits,VkMemoryPropertyFlags flags){
        for(uint32_t i=0;i<memory.memoryTypeCount;i++)
            if((bits&(1U<<i)) && (memory.memoryTypes[i].propertyFlags&flags)==flags)return i;
        throw std::runtime_error("no compatible Vulkan memory");
    }
    void buffer(Buffer& b,VkDeviceSize bytes,VkBufferUsageFlags usage){
        b.clear();b.device=device;b.bytes=bytes;
        VkBufferCreateInfo ci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
        const bool staged=indirect && usage!=VK_BUFFER_USAGE_TRANSFER_DST_BIT;
        ci.size=bytes;ci.usage=usage;ci.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
        if(staged)ci.usage|=VK_BUFFER_USAGE_TRANSFER_DST_BIT;
        check(vkCreateBuffer(device,&ci,nullptr,&b.handle),"buffer");
        VkMemoryRequirements req;vkGetBufferMemoryRequirements(device,b.handle,&req);
        VkMemoryAllocateInfo ma{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        ma.allocationSize=req.size;
        ma.memoryTypeIndex=heap(req.memoryTypeBits,staged?VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT:
            (VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT));
        check(vkAllocateMemory(device,&ma,nullptr,&b.memory),"buffer memory");
        check(vkBindBufferMemory(device,b.handle,b.memory,0),"bind buffer");
        if(staged){
            b.staging.resize(bytes);b.data=b.staging.data();
            return;
        }
        check(vkMapMemory(device,b.memory,0,bytes,0,&b.data),"map");
        b.mapped=true;
        require(b.data!=nullptr,"null Vulkan mapping");
    }
    void update(const Buffer& b,VkDeviceSize count,VkPipelineStageFlags stage,VkAccessFlags access){
        if(b.staging.empty()||!count)return;
        require(count<=b.bytes && !(count%4),"invalid transfer size");
        constexpr VkDeviceSize block=65536;
        for(VkDeviceSize offset=0;offset<count;offset+=block)
            vkCmdUpdateBuffer(cmd,b.handle,offset,std::min(block,count-offset),b.staging.data()+offset);
        VkBufferMemoryBarrier barrier{VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER};
        barrier.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;barrier.dstAccessMask=access;
        barrier.srcQueueFamilyIndex=barrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
        barrier.buffer=b.handle;barrier.size=count;
        vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,stage,0,0,nullptr,1,&barrier,0,nullptr);
    }
    VkImageView view(VkImage img,VkFormat format,VkImageAspectFlags aspect,uint32_t levels=1){
        VkImageViewCreateInfo vc{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        vc.image=img;vc.viewType=VK_IMAGE_VIEW_TYPE_2D;vc.format=format;
        vc.subresourceRange={aspect,0,levels,0,1};
        VkImageView result{};
        check(vkCreateImageView(device,&vc,nullptr,&result),"image view");
        return result;
    }
    void picture(Image& img,uint32_t w,uint32_t h,VkFormat format,VkImageUsageFlags usage,uint32_t levels=1){
        img.clear();img.device=device;
        VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        ci.imageType=VK_IMAGE_TYPE_2D;ci.extent={w,h,1};ci.format=format;
        ci.mipLevels=levels;ci.arrayLayers=1;ci.samples=VK_SAMPLE_COUNT_1_BIT;
        ci.tiling=VK_IMAGE_TILING_OPTIMAL;ci.usage=usage;
        ci.sharingMode=VK_SHARING_MODE_EXCLUSIVE;ci.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;
        check(vkCreateImage(device,&ci,nullptr,&img.handle),"image");
        VkMemoryRequirements req;vkGetImageMemoryRequirements(device,img.handle,&req);
        VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        alloc.allocationSize=req.size;
        alloc.memoryTypeIndex=heap(req.memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        check(vkAllocateMemory(device,&alloc,nullptr,&img.memory),"image memory");
        check(vkBindImageMemory(device,img.handle,img.memory,0),"bind image");
        img.view=view(img.handle,format,format==depth?VK_IMAGE_ASPECT_DEPTH_BIT:VK_IMAGE_ASPECT_COLOR_BIT,levels);
    }
    // Geometry on mobile uses host-visible coherent memory. Append morph
    // offsets only on rigs that carry them. Static meshes use a constant zero binding.
    GLuint mesh(const vector<Vertex>& vertices,const vector<unsigned>& faces,const vector<Delta>& deltas) override{
        require(!vertices.empty()&&!faces.empty(),"Vulkan mesh");
        auto id=++serial;
        try{
            auto& m=meshes[id];
            m.morphOffset=deltas.empty()?0:vertices.size()*sizeof(Vertex);
            m.firstIndex=vertices.size()*sizeof(Vertex)+deltas.size()*sizeof(Delta);
            buffer(m.buffer,m.firstIndex+faces.size()*sizeof(unsigned),
                VK_BUFFER_USAGE_VERTEX_BUFFER_BIT|VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
            auto data=static_cast<unsigned char*>(m.buffer.data);
            memcpy(data,vertices.data(),vertices.size()*sizeof(Vertex));
            if(!deltas.empty())memcpy(data+vertices.size()*sizeof(Vertex),deltas.data(),deltas.size()*sizeof(Delta));
            memcpy(data+m.firstIndex,faces.data(),faces.size()*sizeof(unsigned));
            if(!m.buffer.staging.empty()){
                begin();
                update(m.buffer,m.buffer.bytes,VK_PIPELINE_STAGE_VERTEX_INPUT_BIT,
                    VK_ACCESS_INDEX_READ_BIT|VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT);
                submit();wait();
                Bytes().swap(m.buffer.staging);m.buffer.data=nullptr;
            }
        }catch(...){meshes.erase(id);throw;}
        return id;
    }
    void freeMesh(GLuint id) override{meshes.erase(id);}
    void freeImage(GLuint id) override{textures.erase(id);}
    void upload(Image& dest,int w,int h,const unsigned char* rgbaData,bool transferOnly=false){
        uint32_t levels=linearBlit&&!transferOnly?1+uint32_t(std::floor(std::log2(std::max(w,h)))):1;
        Buffer staging;
        buffer(staging,VkDeviceSize(w)*h*4,VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
        memcpy(staging.data,rgbaData,staging.bytes);
        picture(dest,w,h,rgba,VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT,levels);
        begin();
        update(staging,staging.bytes,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_ACCESS_TRANSFER_READ_BIT);
        auto barrier=[&](uint32_t first,uint32_t count,VkImageLayout from,VkImageLayout to,
            VkAccessFlags src,VkAccessFlags dst,VkPipelineStageFlags before,VkPipelineStageFlags after){
            VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
            b.srcAccessMask=src;b.dstAccessMask=dst;b.oldLayout=from;b.newLayout=to;
            b.srcQueueFamilyIndex=b.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
            b.image=dest.handle;b.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,first,count,0,1};
            vkCmdPipelineBarrier(cmd,before,after,0,0,nullptr,0,nullptr,1,&b);
        };
        barrier(0,levels,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,0,
            VK_ACCESS_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT);
        VkBufferImageCopy copy{};
        copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
        copy.imageExtent={uint32_t(w),uint32_t(h),1};
        vkCmdCopyBufferToImage(cmd,staging.handle,dest.handle,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
        if(transferOnly){
            barrier(0,1,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_TRANSFER_READ_BIT,
                VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT);
            submit();wait();return;
        }
        for(uint32_t i=1;i<levels;i++){
            barrier(i-1,1,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_TRANSFER_READ_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT);
            VkImageBlit blit{};
            blit.srcSubresource={VK_IMAGE_ASPECT_COLOR_BIT,i-1,0,1};blit.srcOffsets[1]={w,h,1};
            w=std::max(1,w/2);h=std::max(1,h/2);
            blit.dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,i,0,1};blit.dstOffsets[1]={w,h,1};
            vkCmdBlitImage(cmd,dest.handle,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,dest.handle,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&blit,VK_FILTER_LINEAR);
        }
        if(levels>1)barrier(0,levels-1,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            VK_ACCESS_TRANSFER_READ_BIT,VK_ACCESS_SHADER_READ_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
        barrier(levels-1,1,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
        submit();wait();
    }
    GLuint image(int w,int h,const unsigned char* pixels) override{
        auto id=++serial;
        try{upload(textures[id],w,h,pixels);}
        catch(...){textures.erase(id);throw;}
        return id;
    }
    ~Device(){
        if(device){
            vkDeviceWaitIdle(device);meshes.clear();textures.clear();
            if(fence)vkDestroyFence(device,fence,nullptr);
            if(pool)vkDestroyCommandPool(device,pool,nullptr);
            vkDestroyDevice(device,nullptr);
        }
        if(surface)vkDestroySurfaceKHR(instance,surface,nullptr);
        if(instance)vkDestroyInstance(instance,nullptr);
#ifdef __ANDROID__
        if(window)ANativeWindow_release(window);
#endif
    }
};
} // namespace vkmeadow
