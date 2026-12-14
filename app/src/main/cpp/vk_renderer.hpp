#pragma once
#include "vk_passes.hpp"

namespace vkmeadow {
// One in-flight frame per surface. The cap on wallpaper FPS makes a second
// full set of color, depth and glow attachments unnecessary.
struct VulkanRenderer final : Passes, Stage {
    Image shadow,scene,z,glowX,glowY,mirror,mirrorZ,headless;
    Buffer readback;
    VkFramebuffer shadowFB{},sceneFB{},horizFB{},vertFB{},mirrorFB{};
    VkSwapchainKHR chain{};
    VkSemaphore acquired{};
    vector<VkSemaphore> ready;
    vector<VkImage> swapImages;
    vector<VkImageView> views;
    vector<VkFramebuffer> targets;
    uint32_t width=0,height=0;
    int lastWidth=0,lastHeight=0,lastShadow=0;
    bool recreate=false;
    VulkanRenderer():Stage(static_cast<GpuAssets*>(this)){}
    VulkanRenderer(const VulkanRenderer&)=delete;
    void init(void* nativeWindow,const ShaderFile& files){
        open(nativeWindow);
        setup(files);
        readAsset=files;
    }
    void change(Bytes bytes,bool custom,int variant=0) override{
        wait();
        Stage::change(std::move(bytes),custom,variant);
        staleSets=true;
    }
    VkFramebuffer framebuffer(VkRenderPass pass,uint32_t w,uint32_t h,std::initializer_list<VkImageView> attachments){
        VkFramebufferCreateInfo ci{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        ci.renderPass=pass;ci.attachmentCount=attachments.size();ci.pAttachments=attachments.begin();
        ci.width=w;ci.height=h;ci.layers=1;
        VkFramebuffer fb{};check(vkCreateFramebuffer(device,&ci,nullptr,&fb),"framebuffer");return fb;
    }
    void clearTargets(){
        for(auto fb:{shadowFB,sceneFB,horizFB,vertFB,mirrorFB})if(fb)vkDestroyFramebuffer(device,fb,nullptr);
        shadowFB=sceneFB=horizFB=vertFB=mirrorFB=VK_NULL_HANDLE;
        mirror.clear();mirrorZ.clear();
        for(auto fb:targets)vkDestroyFramebuffer(device,fb,nullptr);
        targets.clear();
        for(auto v:views)vkDestroyImageView(device,v,nullptr);
        views.clear();swapImages.clear();
        for(auto s:ready)if(s)vkDestroySemaphore(device,s,nullptr);
        ready.clear();
        if(acquired)vkDestroySemaphore(device,acquired,nullptr);
        acquired=VK_NULL_HANDLE;
        if(chain)vkDestroySwapchainKHR(device,chain,nullptr);
        chain=VK_NULL_HANDLE;
        shadow.clear();scene.clear();z.clear();glowX.clear();glowY.clear();headless.clear();readback.clear();
    }
    void swapchain(bool preview=false){
        VkSurfaceCapabilitiesKHR caps{};
        check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(adapter,surface,&caps),"surface capabilities");
        VkExtent2D size=caps.currentExtent;
        if(size.width==UINT32_MAX){
            size.width=std::clamp(width,caps.minImageExtent.width,caps.maxImageExtent.width);
            size.height=std::clamp(height,caps.minImageExtent.height,caps.maxImageExtent.height);
        }
        require(size.width>0&&size.height>0,"surface not ready");
        width=size.width;height=size.height;
        VkSwapchainCreateInfoKHR ci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
        ci.surface=surface;ci.minImageCount=caps.minImageCount+1;
        if(caps.maxImageCount)ci.minImageCount=std::min(ci.minImageCount,caps.maxImageCount);
        ci.imageFormat=displayFormat;ci.imageColorSpace=VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
        ci.imageExtent=size;ci.imageArrayLayers=1;ci.imageUsage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        if(preview){
            if(!(caps.supportedUsageFlags&VK_IMAGE_USAGE_TRANSFER_DST_BIT))return;
            ci.imageUsage|=VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        }
        ci.imageSharingMode=VK_SHARING_MODE_EXCLUSIVE;
        ci.preTransform=(caps.supportedTransforms&VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR)?
            VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR:caps.currentTransform;
        for(auto alpha:{VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR,
                        VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR}){
            if(caps.supportedCompositeAlpha&alpha){ci.compositeAlpha=alpha;break;}
        }
        ci.presentMode=VK_PRESENT_MODE_FIFO_KHR;ci.clipped=VK_TRUE;
        check(vkCreateSwapchainKHR(device,&ci,nullptr,&chain),"swapchain");
        uint32_t n=0;
        check(vkGetSwapchainImagesKHR(device,chain,&n,nullptr),"swap images");
        swapImages.resize(n);
        check(vkGetSwapchainImagesKHR(device,chain,&n,swapImages.data()),"swapchain images");
        VkSemaphoreCreateInfo sem{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        check(vkCreateSemaphore(device,&sem,nullptr,&acquired),"acquire semaphore");
        ready.resize(n);
        for(uint32_t i=0;i<n;i++){
            auto v=view(swapImages[i],displayFormat,VK_IMAGE_ASPECT_COLOR_BIT);
            views.push_back(v);
            targets.push_back(framebuffer(output,width,height,{v}));
            // A present wait may outlive its command fence. Use one semaphore
            // per image and reuse it only once that same image is acquired.
            check(vkCreateSemaphore(device,&sem,nullptr,&ready[i]),"present semaphore");
        }
    }
    // Present a small, character-free still while the model is decoded. This
    // uses the same Android surface as the live renderer, with no Canvas lock.
    bool snapshot(int w,int h,int iw,int ih,const unsigned char* data) override{
        if(!surface||!linearBlit||chain)return false;
        VkFormatProperties caps{};
        vkGetPhysicalDeviceFormatProperties(adapter,displayFormat,&caps);
        if(!(caps.optimalTilingFeatures&VK_FORMAT_FEATURE_BLIT_DST_BIT))return false;
        width=w;height=h;swapchain(true);
        if(!chain)return false;
        Image still;
        upload(still,iw,ih,data,true);
        uint32_t index=0;
        auto rc=vkAcquireNextImageKHR(device,chain,2000000000ULL,acquired,VK_NULL_HANDLE,&index);
        if(rc==VK_ERROR_OUT_OF_DATE_KHR){recreate=true;return false;}
        if(rc!=VK_SUBOPTIMAL_KHR)check(rc,"acquire preview");
        begin();
        VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
        barrier.srcQueueFamilyIndex=barrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
        barrier.oldLayout=VK_IMAGE_LAYOUT_UNDEFINED;barrier.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barrier.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.image=swapImages[index];
        barrier.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
        vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,
            0,0,nullptr,0,nullptr,1,&barrier);
        auto p=crop(width,height,iw,ih);
        VkImageBlit blit{};
        blit.srcSubresource=blit.dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
        blit.srcOffsets[0]={p.x,p.y,0};blit.srcOffsets[1]={iw-p.x,ih-p.y,1};
        blit.dstOffsets[1]={int(width),int(height),1};
        vkCmdBlitImage(cmd,still.handle,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,swapImages[index],
                       VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&blit,VK_FILTER_LINEAR);
        barrier.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;barrier.dstAccessMask=0;
        barrier.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;barrier.newLayout=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
            0,0,nullptr,0,nullptr,1,&barrier);
        submit(acquired,ready[index],VK_PIPELINE_STAGE_TRANSFER_BIT);
        rc=present(index);
        wait();
        if(rc==VK_ERROR_OUT_OF_DATE_KHR){recreate=true;return false;}
        if(rc!=VK_SUBOPTIMAL_KHR)check(rc,"present preview");
        return true;
    }
    VkResult present(uint32_t image){
        VkPresentInfoKHR info{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
        info.waitSemaphoreCount=1;info.pWaitSemaphores=&ready[image];
        info.swapchainCount=1;info.pSwapchains=&chain;info.pImageIndices=&image;
        return vkQueuePresentKHR(queue,&info);
    }
    void resize(int w,int h){
        check(vkDeviceWaitIdle(device),"resize");
        const bool reusePreview=chain&&lastWidth==0&&!recreate&&width==uint32_t(w)&&height==uint32_t(h);
        if(!reusePreview){
            clearTargets();
            width=w;height=h;
            if(surface)swapchain();
        }
        if(!surface){
            picture(headless,w,h,rgba,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
            targets.push_back(framebuffer(output,w,h,{headless.view}));
            buffer(readback,VkDeviceSize(w)*h*4,VK_BUFFER_USAGE_TRANSFER_DST_BIT);
        }
        const auto zUsage=VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT;
        const auto usage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT;
        picture(shadow,resolution,resolution,depth,zUsage);
        picture(scene,sw,sh,rgba,usage);picture(z,sw,sh,depth,zUsage);
        int gw=std::max(1,sw/4),gh=std::max(1,sh/4);
        picture(glowX,gw,gh,rgba,usage);picture(glowY,gw,gh,rgba,usage);
        shadowFB=framebuffer(shadows,resolution,resolution,{shadow.view});
        sceneFB=framebuffer(color,sw,sh,{scene.view,z.view});
        horizFB=framebuffer(glow,gw,gh,{glowX.view});
        vertFB=framebuffer(glow,gw,gh,{glowY.view});
        lastWidth=w;lastHeight=h;lastShadow=resolution;
        recreate=false;staleSets=true;
    }
    // Entering a lake scene only changes these two images. Avoid rebuilding
    // the Android swapchain when the user changes scenery.
    void waterTargets(){
        if(bool(mirrorFB)==reflections())return;
        if(mirrorFB){
            vkDestroyFramebuffer(device,mirrorFB,nullptr);mirrorFB=VK_NULL_HANDLE;
            mirror.clear();mirrorZ.clear();
        }else{
            picture(mirror,rw(),rh(),rgba,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT);
            picture(mirrorZ,rw(),rh(),depth,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT);
            mirrorFB=framebuffer(color,rw(),rh(),{mirror.view,mirrorZ.view});
        }
        staleSets=true;
    }
    void startPass(VkRenderPass pass,VkFramebuffer fb,uint32_t w,uint32_t h){
        VkClearValue cv[2]{};
        cv[0].color.float32[3]=(mirrorFB && fb==mirrorFB)?0.f:1.f;
        if(pass==shadows)cv[0].depthStencil={1.f,0};
        cv[1].depthStencil={1.f,0};
        VkRenderPassBeginInfo bi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
        bi.renderPass=pass;bi.framebuffer=fb;
        bi.renderArea.extent={w,h};bi.clearValueCount=pass==color?2:1;bi.pClearValues=cv;
        vkCmdBeginRenderPass(cmd,&bi,VK_SUBPASS_CONTENTS_INLINE);
        VkViewport viewport{0,0,float(w),float(h),0,1};
        vkCmdSetViewport(cmd,0,1,&viewport);vkCmdSetScissor(cmd,0,1,&bi.renderArea);
    }
    void bind(VkDescriptorSet set){
        vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,pipelineLayout,0,1,&set,0,nullptr);
    }
    void push(const Item& draw){
        vkCmdPushConstants(cmd,pipelineLayout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,
            0,sizeof(Item),&draw);
    }
    void fullscreen(VkPipeline pipeline,VkDescriptorSet set,const Item& item={}){
        vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline);
        bind(set);push(item);vkCmdDraw(cmd,3,1,0,0);
    }
    void geometry(bool depthPass,bool reflected=false){
        VkPipeline bound{};
        GLuint previous=0;
        VkDescriptorSet last{};
        for(auto& packet:packets){
            if(depthPass&&!packet.cast)continue;
            auto& mesh=meshes.at(packet.mesh->vao);
            bool morph=mesh.morphOffset!=0;
            VkPipeline p=depthPass?(morph?castMorph:cast):(morph?toonMorph:toon);
            if(bound!=p){
                vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,p);bound=p;
            }
            if(previous!=packet.mesh->vao){
                VkBuffer buffers[]={mesh.buffer.handle,morph?mesh.buffer.handle:zeros.handle};
                VkDeviceSize offsets[]={0,mesh.morphOffset};
                vkCmdBindVertexBuffers(cmd,0,2,buffers,offsets);
                vkCmdBindIndexBuffer(cmd,mesh.buffer.handle,mesh.firstIndex,VK_INDEX_TYPE_UINT32);
                previous=packet.mesh->vao;
            }
            auto set=materials.at(packet.texture);
            if(set!=last){bind(set);last=set;}
            Item item;
            item.object=packet.model;item.diffuse=packet.diffuse;
            item.flags=ivec4(packet.prop,packet.kind,packet.boneBase,
                            (packet.hero?1:0)|(packet.texture?2:0)|(depthPass?4:0));
            item.params.x=packet.cutoff;
            item.params.w=reflected?waterY():0.f;
            push(item);
            vkCmdDrawIndexed(cmd,packet.count,1,packet.first,0,0);
        }
    }
    void record(uint32_t image,float t){
        Uniforms uniforms{vp,sunVP,inverse(vp),boat,vec4(dir,0),vec4(lightColor,0),vec4(haze,0),
            vec4(skyTop,0),vec4(eye,0),vec4(t,jump,lighting,place),vec4(outlines,economy,height/930.f,elapsed),
            vec4(1.f/sw,1.f/sh,width,height),vec4(expression,0)};
        memcpy(frameData.data,&uniforms,sizeof(uniforms));
        require(bones.size()*sizeof(mat4)<=boneData.bytes,"joint buffer");
        if(!bones.empty())memcpy(boneData.data,bones.data(),bones.size()*sizeof(mat4));
        begin();
        update(frameData,sizeof(uniforms),VK_PIPELINE_STAGE_VERTEX_SHADER_BIT|
            VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,VK_ACCESS_UNIFORM_READ_BIT);
        update(boneData,bones.size()*sizeof(mat4),VK_PIPELINE_STAGE_VERTEX_SHADER_BIT,VK_ACCESS_SHADER_READ_BIT);
        update(zeros,sizeof(Delta),VK_PIPELINE_STAGE_VERTEX_INPUT_BIT,VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT);
        startPass(shadows,shadowFB,resolution,resolution);
        geometry(true);vkCmdEndRenderPass(cmd);
        if(reflections()){
            startPass(color,mirrorFB,rw(),rh());
            geometry(false,true);vkCmdEndRenderPass(cmd);
        }
        startPass(color,sceneFB,sw,sh);
        fullscreen(background,lake);geometry(false);vkCmdEndRenderPass(cmd);
        if(bloomOn()){
            int gw=std::max(1,sw/4),gh=std::max(1,sh/4);
            startPass(glow,horizFB,gw,gh);
            Item x;x.flags.w=1;x.params.y=1.f/gw;
            fullscreen(blur,glowHorizontal,x);vkCmdEndRenderPass(cmd);
            startPass(glow,vertFB,gw,gh);
            Item y;y.params.z=1.f/gh;
            fullscreen(blur,glowVertical,y);vkCmdEndRenderPass(cmd);
        }
        startPass(output,targets.at(image),width,height);
        fullscreen(finishPass,bloomOn()?display:displayDark);
        vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,particles);
        if(place!=2)vkCmdDraw(cmd,6,46,0,0);
        if(patting())vkCmdDraw(cmd,6,5,0,46);
        vkCmdEndRenderPass(cmd);
        if(!surface){
            VkBufferImageCopy copy{};copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
            copy.imageExtent={width,height,1};
            vkCmdCopyImageToBuffer(cmd,headless.handle,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,readback.handle,1,&copy);
            VkMemoryBarrier barrier{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
            barrier.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;barrier.dstAccessMask=VK_ACCESS_HOST_READ_BIT;
            vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,1,&barrier,0,nullptr,0,nullptr);
        }
    }
    void frame(int w,int h,float t,float yaw,float pitch,float zoom,int theme,bool full,int trigger) override{
        wait();
        if(loadedPlace!=place)staleSets=true;
        prepare(w,h,t,yaw,pitch,zoom,theme,full,trigger);
        for(int attempt=0;attempt<2;attempt++){
            if(recreate||w!=lastWidth||h!=lastHeight||resolution!=lastShadow)resize(w,h);
            waterTargets();
            updateSets(shadow,scene,z,glowX,glowY,mirror);
            uint32_t image=0;
            if(surface){
                auto r=vkAcquireNextImageKHR(device,chain,2000000000ULL,acquired,VK_NULL_HANDLE,&image);
                if(r==VK_ERROR_OUT_OF_DATE_KHR){recreate=true;continue;}
                if(r!=VK_SUBOPTIMAL_KHR)check(r,"acquire");
            }
            record(image,t);
            if(!surface){
                submit();wait();return;
            }
            submit(acquired,ready[image]);
            auto rc=present(image);
            if(rc==VK_ERROR_OUT_OF_DATE_KHR){wait();recreate=true;continue;}
            if(rc!=VK_SUBOPTIMAL_KHR)check(rc,"present");
            return;
        }
        throw std::runtime_error("Vulkan surface unavailable");
    }
    ~VulkanRenderer() override{
        if(device){vkDeviceWaitIdle(device);clearTargets();}
    }
};
} // namespace vkmeadow
