#pragma once
#include "vk_device.hpp"
namespace vkmeadow {
// Layout matches tools/spirv.py. Only full vec4 slots are used in the uniform
// and push-constant blocks, including on Android builds with unaligned GLM types.
struct Uniforms {
    mat4 camera,sunMatrix,inverseCamera,ship;
    vec4 sunDirection,sunColor,horizon,zenith,viewer;
    vec4 state,options,screenSize,face;
};
struct Item {
    mat4 object{1};
    vec4 diffuse{1};
    ivec4 flags{0,0,-1,0};
    vec4 params{0};
};
static_assert(sizeof(Uniforms)==400 && sizeof(Item)==112,"shader ABI");
using ShaderFile=std::function<Bytes(const string&)>;
struct Passes : Device {
    VkDescriptorSetLayout layout{};
    VkDescriptorPool descriptors{};
    VkPipelineLayout pipelineLayout{};
    VkSampler albedo{},bilinear{},compare{},nearest{};
    Buffer frameData,boneData,zeros;
    Image white;
    VkRenderPass shadows{},color{},glow{},output{};
    VkPipeline cast{},castMorph{},toon{},toonMorph{},background{},blur{},finishPass{},particles{};
    VkPipelineCache cache{};
    VkFormat displayFormat=rgba;
    std::map<GLuint,VkDescriptorSet> materials;
    VkDescriptorSet lake{},glowHorizontal{},glowVertical{},display{},displayDark{};
    bool staleSets=true;

    VkSampler sampler(bool repeat,bool linear,bool comparison){
        VkSamplerCreateInfo config{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
        config.minFilter=config.magFilter=linear?VK_FILTER_LINEAR:VK_FILTER_NEAREST;
        config.mipmapMode=repeat?VK_SAMPLER_MIPMAP_MODE_LINEAR:VK_SAMPLER_MIPMAP_MODE_NEAREST;
        config.maxLod=repeat?16.f:0.f;
        config.addressModeU=config.addressModeV=config.addressModeW=
            repeat?VK_SAMPLER_ADDRESS_MODE_REPEAT:VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        config.compareEnable=comparison;config.compareOp=VK_COMPARE_OP_LESS_OR_EQUAL;
        VkSampler s{};check(vkCreateSampler(device,&config,nullptr,&s),"sampler");return s;
    }
    VkRenderPass pass(VkFormat format,bool depthOn,bool final){
        const bool hasColor=format!=VK_FORMAT_UNDEFINED;
        VkAttachmentDescription attachments[2]{};
        uint32_t count=0;
        if(hasColor){
            auto& a=attachments[count++];
            a.format=format;a.samples=VK_SAMPLE_COUNT_1_BIT;
            a.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;a.storeOp=VK_ATTACHMENT_STORE_OP_STORE;
            a.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE;a.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;
            a.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;
            a.finalLayout=final?(surface?VK_IMAGE_LAYOUT_PRESENT_SRC_KHR:VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL):
                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        }
        if(depthOn){
            auto& a=attachments[count++];
            a.format=depth;a.samples=VK_SAMPLE_COUNT_1_BIT;
            a.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;a.storeOp=VK_ATTACHMENT_STORE_OP_STORE;
            a.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE;a.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;
            a.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;a.finalLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
        }
        VkAttachmentReference rgbaRef{0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
        VkAttachmentReference zRef{hasColor?1u:0u,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
        VkSubpassDescription sub{};
        sub.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS;
        if(hasColor){sub.colorAttachmentCount=1;sub.pColorAttachments=&rgbaRef;}
        if(depthOn)sub.pDepthStencilAttachment=&zRef;
        // This includes shadow -> main, main -> both post effects and the
        // previous frame's shader reads before attachment reuse.
        VkSubpassDependency deps[2]{};
        const auto stages=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|
                          VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
        const auto writes=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        deps[0].srcSubpass=VK_SUBPASS_EXTERNAL;deps[0].dstSubpass=0;
        deps[0].srcStageMask=VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT|stages;
        deps[0].dstStageMask=stages;deps[0].srcAccessMask=VK_ACCESS_SHADER_READ_BIT|writes;
        deps[0].dstAccessMask=writes;
        deps[1].srcSubpass=0;deps[1].dstSubpass=VK_SUBPASS_EXTERNAL;
        deps[1].srcStageMask=stages;deps[1].dstStageMask=VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT|VK_PIPELINE_STAGE_TRANSFER_BIT;
        deps[1].srcAccessMask=writes;deps[1].dstAccessMask=VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_TRANSFER_READ_BIT;
        VkRenderPassCreateInfo cfg{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
        cfg.attachmentCount=count;cfg.pAttachments=attachments;cfg.subpassCount=1;cfg.pSubpasses=&sub;
        cfg.dependencyCount=2;cfg.pDependencies=deps;
        VkRenderPass p{};check(vkCreateRenderPass(device,&cfg,nullptr,&p),"render pass");return p;
    }
    VkShaderModule load(const ShaderFile& read,const char* part){
        Bytes bytes=read(string("vk/")+part+".spv");
        require(!bytes.empty() && bytes.size()%4==0,"SPIR-V data");
        VkShaderModuleCreateInfo create{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        create.codeSize=bytes.size();create.pCode=reinterpret_cast<const uint32_t*>(bytes.data());
        VkShaderModule handle{};check(vkCreateShaderModule(device,&create,nullptr,&handle),part);
        return handle;
    }
    VkPipeline pipeline(const ShaderFile& read,VkRenderPass pass,const char* vs,const char* fs,bool morph=false,bool blend=false){
        const bool meshInput=std::strcmp(vs,"model.vert")==0;
        const bool depthTest=pass==shadows||pass==color;
        VkVertexInputBindingDescription bindings[]={
            {0,sizeof(Vertex),VK_VERTEX_INPUT_RATE_VERTEX},
            {1,sizeof(Delta),morph?VK_VERTEX_INPUT_RATE_VERTEX:VK_VERTEX_INPUT_RATE_INSTANCE}};
        VkVertexInputAttributeDescription attrs[]={
            {0,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(Vertex,p)},
            {1,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(Vertex,n)},
            {2,0,VK_FORMAT_R32G32B32A32_SFLOAT,offsetof(Vertex,color)},
            {3,0,VK_FORMAT_R32G32_SFLOAT,offsetof(Vertex,uv)},
            {4,0,VK_FORMAT_R32G32B32A32_SFLOAT,offsetof(Vertex,joints)},
            {5,0,VK_FORMAT_R32G32B32A32_SFLOAT,offsetof(Vertex,weights)},
            {6,1,VK_FORMAT_R32G32B32_SFLOAT,offsetof(Delta,blink)},
            {7,1,VK_FORMAT_R32G32B32_SFLOAT,offsetof(Delta,smile)},
            {8,1,VK_FORMAT_R32G32B32_SFLOAT,offsetof(Delta,mouth)}};
        VkPipelineVertexInputStateCreateInfo input{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        if(meshInput){
            input.vertexBindingDescriptionCount=2;input.pVertexBindingDescriptions=bindings;
            input.vertexAttributeDescriptionCount=9;input.pVertexAttributeDescriptions=attrs;
        }
        VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
        assembly.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
        vp.viewportCount=1;vp.scissorCount=1;
        VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
        raster.polygonMode=VK_POLYGON_MODE_FILL;raster.cullMode=VK_CULL_MODE_NONE;
        raster.frontFace=VK_FRONT_FACE_COUNTER_CLOCKWISE;raster.lineWidth=1.f;
        VkPipelineMultisampleStateCreateInfo samples{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
        samples.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT;
        VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
        ds.depthTestEnable=depthTest;ds.depthWriteEnable=depthTest;
        ds.depthCompareOp=meshInput?VK_COMPARE_OP_LESS:VK_COMPARE_OP_LESS_OR_EQUAL;
        VkPipelineColorBlendAttachmentState att{};
        att.blendEnable=blend;att.colorWriteMask=15;
        att.srcColorBlendFactor=VK_BLEND_FACTOR_SRC_ALPHA;att.dstColorBlendFactor=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        att.srcAlphaBlendFactor=VK_BLEND_FACTOR_ONE;att.dstAlphaBlendFactor=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        VkPipelineColorBlendStateCreateInfo colorBlend{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
        if(pass!=shadows){colorBlend.attachmentCount=1;colorBlend.pAttachments=&att;}
        VkDynamicState values[]={VK_DYNAMIC_STATE_VIEWPORT,VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo dynamic{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
        dynamic.dynamicStateCount=2;dynamic.pDynamicStates=values;
        VkPipelineShaderStageCreateInfo stages[2]{};
        for(int i=0;i<2;i++){
            stages[i].sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            stages[i].stage=i?VK_SHADER_STAGE_FRAGMENT_BIT:VK_SHADER_STAGE_VERTEX_BIT;
            stages[i].pName="main";
        }
        VkGraphicsPipelineCreateInfo cfg{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        cfg.stageCount=2;cfg.pStages=stages;
        cfg.pVertexInputState=&input;cfg.pInputAssemblyState=&assembly;
        cfg.pViewportState=&vp;cfg.pRasterizationState=&raster;cfg.pMultisampleState=&samples;
        cfg.pDepthStencilState=&ds;cfg.pColorBlendState=&colorBlend;cfg.pDynamicState=&dynamic;
        cfg.layout=pipelineLayout;cfg.renderPass=pass;
        VkPipeline result{};
        stages[0].module=load(read,vs);
        try{stages[1].module=load(read,fs);}catch(...){
            vkDestroyShaderModule(device,stages[0].module,nullptr);throw;
        }
        auto status=vkCreateGraphicsPipelines(device,cache,1,&cfg,nullptr,&result);
        for(auto& stage:stages)vkDestroyShaderModule(device,stage.module,nullptr);
        check(status,fs);
        return result;
    }
    void setup(const ShaderFile& read){
        if(surface){
            uint32_t count=0;
            check(vkGetPhysicalDeviceSurfaceFormatsKHR(adapter,surface,&count,nullptr),"surface formats");
            require(count>0,"no surface formats");
            vector<VkSurfaceFormatKHR> formats(count);
            check(vkGetPhysicalDeviceSurfaceFormatsKHR(adapter,surface,&count,formats.data()),"surface format list");
            displayFormat=VK_FORMAT_UNDEFINED;
            for(auto& f:formats){
                if(f.colorSpace!=VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)continue;
                if(f.format==rgba||f.format==VK_FORMAT_UNDEFINED){displayFormat=rgba;break;}
                if(f.format==VK_FORMAT_B8G8R8A8_UNORM)displayFormat=f.format;
            }
            require(displayFormat!=VK_FORMAT_UNDEFINED,"needs RGBA8 or BGRA8 UNORM");
        }
        VkDescriptorSetLayoutBinding bindings[5]{};
        for(uint32_t i=0;i<5;i++){
            auto& b=bindings[i];b.binding=i;b.descriptorCount=1;
            b.descriptorType=i==0?VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER:(i==1?VK_DESCRIPTOR_TYPE_STORAGE_BUFFER:VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER);
            b.stageFlags=i==0?VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT:(i==1?VK_SHADER_STAGE_VERTEX_BIT:VK_SHADER_STAGE_FRAGMENT_BIT);
        }
        VkDescriptorSetLayoutCreateInfo set{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        set.bindingCount=5;set.pBindings=bindings;
        check(vkCreateDescriptorSetLayout(device,&set,nullptr,&layout),"descriptor layout");
        VkPushConstantRange range{VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(Item)};
        VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        pl.setLayoutCount=1;pl.pSetLayouts=&layout;pl.pushConstantRangeCount=1;pl.pPushConstantRanges=&range;
        check(vkCreatePipelineLayout(device,&pl,nullptr,&pipelineLayout),"pipeline layout");
        buffer(frameData,sizeof(Uniforms),VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
        buffer(boneData,16384*sizeof(mat4),VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
        buffer(zeros,sizeof(Delta),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
        std::memset(zeros.data,0,sizeof(Delta));
        const unsigned char pixel[4]={255,255,255,255};
        upload(white,1,1,pixel);
        albedo=sampler(true,true,false);
        bilinear=sampler(false,true,false);
        nearest=sampler(false,false,false);
        compare=sampler(false,linearDepth,true);
        shadows=pass(VK_FORMAT_UNDEFINED,true,false);
        color=pass(rgba,true,false);glow=pass(rgba,false,false);
        output=pass(displayFormat,false,true);
        VkPipelineCacheCreateInfo pc{VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO};
        check(vkCreatePipelineCache(device,&pc,nullptr,&cache),"pipeline cache");
        cast=pipeline(read,shadows,"model.vert","depth.frag");
        castMorph=pipeline(read,shadows,"model.vert","depth.frag",true);
        toon=pipeline(read,color,"model.vert","model.frag");
        toonMorph=pipeline(read,color,"model.vert","model.frag",true);
        background=pipeline(read,color,"screen.vert","sky.frag");
        blur=pipeline(read,glow,"screen.vert","glow.frag");
        finishPass=pipeline(read,output,"flip.vert","finish.frag");
        particles=pipeline(read,output,"motes.vert","sparkle.frag",false,true);
    }
    VkDescriptorSet allocate(VkSampler sampler,VkImageView tex,VkSampler shadowSampler,
                             VkImageView depthView,VkImageView bloom){
        VkDescriptorSetAllocateInfo alloc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        alloc.descriptorPool=descriptors;alloc.descriptorSetCount=1;alloc.pSetLayouts=&layout;
        VkDescriptorSet set{};
        check(vkAllocateDescriptorSets(device,&alloc,&set),"descriptor set");
        VkDescriptorBufferInfo buffers[]={{frameData.handle,0,frameData.bytes},{boneData.handle,0,boneData.bytes}};
        VkDescriptorImageInfo images[]={
            {sampler,tex,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
            {shadowSampler,depthView,VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL},
            {bilinear,bloom,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}};
        VkWriteDescriptorSet writes[5]{};
        for(uint32_t i=0;i<5;i++){
            auto& w=writes[i];w.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            w.dstSet=set;w.dstBinding=i;w.descriptorCount=1;
            if(i<2){
                w.descriptorType=i?VK_DESCRIPTOR_TYPE_STORAGE_BUFFER:VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
                w.pBufferInfo=&buffers[i];
            }else{w.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;w.pImageInfo=&images[i-2];}
        }
        vkUpdateDescriptorSets(device,5,writes,0,nullptr);
        return set;
    }
    void updateSets(Image& shadow,Image& scene,Image& z,Image& glowX,Image& glowY,Image& mirror){
        if(!staleSets)return;
        if(descriptors)vkDestroyDescriptorPool(device,descriptors,nullptr);
        descriptors=VK_NULL_HANDLE;materials.clear();
        uint32_t n=uint32_t(textures.size())+6;
        VkDescriptorPoolSize sizes[]={{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,n},{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,n},
                                      {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,n*3}};
        VkDescriptorPoolCreateInfo pc{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        pc.maxSets=n;pc.poolSizeCount=3;pc.pPoolSizes=sizes;
        check(vkCreateDescriptorPool(device,&pc,nullptr,&descriptors),"descriptor pool");
        materials[0]=allocate(albedo,white.view,compare,shadow.view,white.view);
        lake=mirror.view?allocate(bilinear,mirror.view,compare,shadow.view,white.view):materials.at(0);
        for(auto& it:textures)materials[it.first]=allocate(albedo,it.second.view,compare,shadow.view,white.view);
        glowHorizontal=allocate(bilinear,scene.view,nearest,z.view,white.view);
        glowVertical=allocate(bilinear,glowX.view,nearest,z.view,white.view);
        display=allocate(bilinear,scene.view,nearest,z.view,glowY.view);
        displayDark=allocate(bilinear,scene.view,nearest,z.view,white.view);
        staleSets=false;
    }
    ~Passes() override{
        if(!device)return;
        vkDeviceWaitIdle(device);
        for(auto p:{cast,castMorph,toon,toonMorph,background,blur,finishPass,particles})if(p)vkDestroyPipeline(device,p,nullptr);
        if(cache)vkDestroyPipelineCache(device,cache,nullptr);
        if(descriptors)vkDestroyDescriptorPool(device,descriptors,nullptr);
        if(pipelineLayout)vkDestroyPipelineLayout(device,pipelineLayout,nullptr);
        if(layout)vkDestroyDescriptorSetLayout(device,layout,nullptr);
        for(auto p:{shadows,color,glow,output})if(p)vkDestroyRenderPass(device,p,nullptr);
        for(auto s:{albedo,bilinear,compare,nearest})if(s)vkDestroySampler(device,s,nullptr);
    }
};
} // namespace vkmeadow
