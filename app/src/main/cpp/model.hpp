#pragma once
#include <GLES3/gl3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/quaternion.hpp>
#include <vector>
#include <string>
#include <memory>
#include <map>
#include <stdexcept>
#include <algorithm>
#include <cmath>
#define CGLTF_IMPLEMENTATION
#include "cgltf.h"
#define STBI_NO_STDIO
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_MAX_DIMENSIONS 4096
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
using namespace glm;
using std::vector;
using Bytes=vector<unsigned char>;
inline void require(bool x,const char *why){if(!x)throw std::runtime_error(why);}
inline vec4 read4(const cgltf_accessor *a,size_t i,vec4 fallback=vec4(0)){
    if(a) require(i<a->count && !a->is_sparse && cgltf_accessor_read_float(a,i,&fallback.x,4),"accessor");
    return fallback;
}
inline mat4 readMatrix(cgltf_accessor *a,size_t i){
    mat4 m(1);
    if(a)require(i<a->count && !a->is_sparse && cgltf_accessor_read_float(a,i,value_ptr(m),16),"matrix");
    return m;
}
struct Vertex{vec3 p,n;vec4 color;vec2 uv;vec4 joints,weights;};
struct Delta { vec3 blink,smile,mouth; };
static_assert(sizeof(Vertex)==80 && sizeof(Delta)==36,"GPU attribute layout");

// The loader owns asset lifetimes. Vulkan can take the unmodified mesh, and GL
// splits skin palettes into compact, draw-local ranges on upload.
struct GpuAssets {
    virtual ~GpuAssets()=default;
    virtual GLuint mesh(const vector<Vertex>&,const vector<unsigned>&,const vector<Delta>&)=0;
    virtual GLuint image(int,int,const unsigned char*)=0;
    virtual void freeMesh(GLuint)=0;
    virtual void freeImage(GLuint)=0;
};
struct Draw {
    static constexpr int capacity=56; // 224 vectors + VP, model and animation parameters.
    struct Range {
        int first;
        int end;
        vector<int> joints;
    };
    vector<Range> ranges;
    GpuAssets* gpu=nullptr;
    GLuint vao=0,vbo=0,ebo=0,shapes=0,texture=0;
    int count=0,node=0;
    float alphaCut=-1;
    explicit Draw(GpuAssets* gpu=nullptr):gpu(gpu){}
    ~Draw(){
        if(gpu){if(vao)gpu->freeMesh(vao);return;}
        glDeleteVertexArrays(1,&vao);glDeleteBuffers(1,&vbo);glDeleteBuffers(1,&ebo);
        glDeleteBuffers(1,&shapes);
    }
    void upload(const vector<Vertex>& vertices,const vector<unsigned>& indices,int jointCount=0,
                const vector<Delta>& deltas={}){
        count=indices.size();
        if(gpu){
            vao=gpu->mesh(vertices,indices,deltas);
            return;
        }
        if(!jointCount){uploadGL(vertices,indices,{});return;}
        vector<int> slots(jointCount,-1),copies(vertices.size(),-1);
        vector<unsigned> faces;
        vector<Vertex> packed;
        vector<Delta> morph;
        packed.reserve(vertices.size());faces.reserve(count);
        int base=0;
        auto begin=[&](int first){
            require(ranges.size()<16384,"too many skin groups");
            if(!ranges.empty())ranges.back().end=first;
            ranges.push_back({first,count,{}});
            std::fill(slots.begin(),slots.end(),-1);
            base=packed.size();
        };
        begin(0);
        for(int i=0;i<count;i+=3){
            // Stop at triangle boundaries. A vertex referenced from two ranges
            // gets a separate local palette index in each.
            int needed=0;
            if(ranges.back().joints.size()>capacity-12){
                int missing[12];
                for(int j=0;j<3;j++){
                    auto& v=vertices[indices[i+j]];
                    for(int k=0;k<4;k++)if(v.weights[k]!=0){
                        int id=int(v.joints[k]);
                        if(slots[id]==-1 && std::find(missing,missing+needed,id)==missing+needed)
                            missing[needed++]=id;
                    }
                }
                if(ranges.back().joints.size()+needed>capacity)begin(i);
            }
            for(int j=0;j<3;j++){
                unsigned original=indices[i+j];
                if(copies[original]<base){
                    auto copy=vertices[original];
                    for(int k=0;k<4;k++){
                        if(copy.weights[k]==0){copy.joints[k]=0;continue;}
                        int id=int(copy.joints[k]);
                        if(slots[id]<0){
                            slots[id]=ranges.back().joints.size();
                            ranges.back().joints.push_back(id);
                        }
                        copy.joints[k]=float(slots[id]);
                    }
                    require(packed.size()<1000000,"skin size");
                    copies[original]=packed.size();packed.push_back(copy);
                    if(!deltas.empty())morph.push_back(deltas[original]);
                }
                faces.push_back(copies[original]);
            }
        }
        uploadGL(packed,faces,morph);
    }
    void uploadGL(const vector<Vertex>& v,const vector<unsigned>& f,const vector<Delta>& morph){
        glGenVertexArrays(1,&vao);glBindVertexArray(vao);
        glGenBuffers(1,&vbo);glBindBuffer(GL_ARRAY_BUFFER,vbo);
        glBufferData(GL_ARRAY_BUFFER,v.size()*sizeof(Vertex),v.data(),GL_STATIC_DRAW);
        glGenBuffers(1,&ebo);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,f.size()*sizeof(unsigned),f.data(),GL_STATIC_DRAW);
        int widths[]={3,3,4,2,4,4};
        size_t offset=0;
        for(int i=0;i<6;i++){
            glEnableVertexAttribArray(i);
            glVertexAttribPointer(i,widths[i],GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)offset);
            offset+=widths[i]*4;
        }
        if(!morph.empty()){
            glGenBuffers(1,&shapes);glBindBuffer(GL_ARRAY_BUFFER,shapes);
            glBufferData(GL_ARRAY_BUFFER,morph.size()*sizeof(Delta),morph.data(),GL_STATIC_DRAW);
            for(int j=0;j<3;j++){
                glEnableVertexAttribArray(6+j);
                glVertexAttribPointer(6+j,3,GL_FLOAT,GL_FALSE,sizeof(Delta),(void*)(j*sizeof(vec3)));
            }
        }
        glBindVertexArray(0);
    }
    void draw(GLuint shader,const mat4* palette,int first,int n){
        if(ranges.empty()){
            glDrawElements(GL_TRIANGLES,n,GL_UNSIGNED_INT,(void*)(size_t(first)*4));return;
        }
        mat4 local[capacity];
        auto uniform=glGetUniformLocation(shader,"bones[0]");
        for(auto& range:ranges){
            int start=std::max(first,range.first),end=std::min(first+n,range.end);
            if(start>=end)continue;
            int total=int(range.joints.size());
            for(int j=0;j<total;j++)local[j]=palette[range.joints[j]];
            if(total)glUniformMatrix4fv(uniform,total,GL_FALSE,value_ptr(local[0]));
            glDrawElements(GL_TRIANGLES,end-start,GL_UNSIGNED_INT,(void*)(size_t(start)*4));
        }
    }
};
struct Pose {
    vec3 p=vec3(0),s=vec3(1);
    quat q=quat(1,0,0,0);
};
struct Model {
    GpuAssets* gpu;
    explicit Model(GpuAssets* gpu=nullptr):gpu(gpu){}
    Bytes bytes;
    std::unique_ptr<cgltf_data,decltype(&cgltf_free)> doc{nullptr,cgltf_free};
    vector<std::unique_ptr<Draw>> batches;
    std::map<cgltf_image*,GLuint> textures;
    vector<Pose> pose,rest;
    vector<mat4> world;
    vector<int> order;
    vector<float> durations;
    vector<std::string> titles;
    vec3 low{1e12f},high{-1e12f};
    mat4 fit{1};
    int idle=0;

    ~Model(){
        for(auto& it:textures){
            if(gpu)gpu->freeImage(it.second);
            else glDeleteTextures(1,&it.second);
        }

    }
    int index(cgltf_node* n){return int(n-doc->nodes);}
    void visit(cgltf_node* n,int depth,vector<bool>& seen){
        require(depth<96&&!seen[index(n)],"tree");
        seen[index(n)]=true;order.push_back(index(n));
        for(size_t j=0;j<n->children_count;j++)visit(n->children[j],depth+1,seen);
    }
    void update(){
        for(int i:order){
            auto& n=doc->nodes[i];auto& a=pose[i];
            auto local=n.has_matrix?make_mat4(n.matrix):scale(translate(mat4(1),a.p)*mat4_cast(a.q),a.s);
            world[i]=n.parent?world[index(n.parent)]*local:local;
        }
    }
    vector<mat4> palette(cgltf_skin *skin){
        vector<mat4> result;
        if(skin){
            require(skin->joints_count>0 && skin->joints_count<=192,"bones");
            for(size_t i=0;i<skin->joints_count;i++)
                result.push_back(world[index(skin->joints[i])]*readMatrix(skin->inverse_bind_matrices,i));
        }
        return result;
    }
    int64_t pixels=0;
    GLuint image(cgltf_image* src){
        require(src && src->buffer_view,"embedded images only");
        if(textures.count(src))return textures[src];
        auto b=src->buffer_view;
        int w,h,c;
        auto raw=cgltf_buffer_view_data(b);
        require(raw && stbi_info_from_memory(raw,b->size,&w,&h,&c) && w<=4096 && h<=4096 && (pixels+=int64_t(w)*h)<=24*1024*1024,"texture size");
        auto data=stbi_load_from_memory(raw,b->size,&w,&h,&c,4);
        require(data,"image");
        if(gpu){
            std::unique_ptr<stbi_uc,decltype(&stbi_image_free)> storage(data,stbi_image_free);
            return textures[src]=gpu->image(w,h,data);
        }
        GLuint id;glGenTextures(1,&id);textures[src]=id;
        glBindTexture(GL_TEXTURE_2D,id);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,data);
        stbi_image_free(data);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        glGenerateMipmap(GL_TEXTURE_2D);
        return id;
    }
    void load(Bytes data,bool custom){
        bytes=std::move(data);
        cgltf_options opt{};opt.type=cgltf_file_type_glb;
        cgltf_data *d=nullptr;
        require(cgltf_parse(&opt,bytes.data(),bytes.size(),&d)==cgltf_result_success,"GLB");
        doc.reset(d);
        require(d->buffers_count==1 && !d->buffers[0].uri && d->nodes_count<=4096 && d->animations_count<=256 && d->accessors_count<=50000,"limits");
        require(cgltf_load_buffers(&opt,d,nullptr)==cgltf_result_success,"buffer");
        for(size_t i=0;i<d->buffer_views_count;i++){
            auto& b=d->buffer_views[i];
            require(b.offset<=d->bin_size && b.size<=d->bin_size-b.offset && !b.has_meshopt_compression,"view");
        }
        for(size_t i=0;i<d->accessors_count;i++){
            auto& a=d->accessors[i];
            require(a.count && a.count<4000000 && a.stride<=512 && a.buffer_view && a.offset<=a.buffer_view->size && !a.is_sparse,"accessor");
        }
        require(cgltf_validate(d)==cgltf_result_success,"invalid glTF");
        vector<bool> seen(d->nodes_count);
        world.resize(d->nodes_count,mat4(1));
        for(size_t i=0;i<d->nodes_count;i++){
            auto& n=d->nodes[i];
            rest.push_back({make_vec3(n.translation),make_vec3(n.scale),make_quat(n.rotation)});
        }
        auto scene=d->scene?d->scene:d->scenes;
        if(scene)for(size_t i=0;i<scene->nodes_count;i++)visit(scene->nodes[i],0,seen);
        else for(size_t i=0;i<d->nodes_count;i++)if(!d->nodes[i].parent)visit(&d->nodes[i],0,seen);
        pose=rest;update();
        size_t total=0,indices=0;
        for(int i:order){
            auto& n=d->nodes[i];if(!n.mesh)continue;
            auto bones=palette(n.skin);
            for(size_t j=0;j<n.mesh->primitives_count;j++){
                auto& pr=n.mesh->primitives[j];
                if(pr.type!=cgltf_primitive_type_triangles)continue;
                auto get=[&](cgltf_attribute_type t){return cgltf_find_accessor(&pr,t,0);};
                auto p=get(cgltf_attribute_type_position),norm=get(cgltf_attribute_type_normal),color=get(cgltf_attribute_type_color),uv=get(cgltf_attribute_type_texcoord),joint=get(cgltf_attribute_type_joints),weight=get(cgltf_attribute_type_weights);
                require(p && (!n.skin||(joint&&weight)) && !pr.has_draco_mesh_compression,"mesh");
                size_t count=pr.indices?pr.indices->count:p->count;
                require((total+=p->count)<=800000 && (indices+=count)<=3200000 && batches.size()<1024 && count%3==0,"size");
                auto& draw=*batches.emplace_back(new Draw(gpu));draw.node=i;
                vec4 tint(1);
                if(auto m=pr.material){
                    if(m->has_pbr_metallic_roughness){
                        auto& base=m->pbr_metallic_roughness;
                        tint=make_vec4(base.base_color_factor);
                        if(base.base_color_texture.texture)draw.texture=image(base.base_color_texture.texture->image);
                    }
                    if(m->alpha_mode==cgltf_alpha_mode_mask)draw.alphaCut=m->alpha_cutoff;
                    if(m->alpha_mode==cgltf_alpha_mode_blend)draw.alphaCut=.04f;
                }
                vector<Vertex> v(p->count);
                vector<unsigned> f(count);
                for(size_t k=0;k<p->count;k++){
                    auto &a=v[k];
                    a={vec3(read4(p,k)),vec3(read4(norm,k)),tint*read4(color,k,vec4(1)),vec2(read4(uv,k)),read4(joint,k),read4(weight,k)};
                    a.color=vec4(pow(max(vec3(a.color),vec3(0)),vec3(1/2.2f)),a.color.w);
                    auto m=world[i];
                    if(n.skin){
                        m=mat4(0);
                        for(int b=0;b<4;b++){
                            float idx=a.joints[b];require(idx>=0 && idx<bones.size(),"joint");
                            m+=bones[int(idx)]*a.weights[b];
                        }
                    }
                    vec3 q=m*vec4(a.p,1);low=min(low,q);high=max(high,q);
                }
                for(size_t k=0;k<count;k++){
                    f[k]=pr.indices?cgltf_accessor_read_index(pr.indices,k):k;
                    require(f[k]<v.size(),"index");
                    if(!norm&&k%3==2){
                        auto& a=v[f[k-2]];auto& b=v[f[k-1]];auto& c=v[f[k]];
                        auto nn=cross(b.p-a.p,c.p-a.p);a.n+=nn;b.n+=nn;c.n+=nn;
                    }
                }
                draw.upload(v,f,bones.size());
            }
        }
        require(!batches.empty(),"empty");
        if(custom){
            auto extent=high-low;
            float size=std::max(extent.y,std::max(extent.x*.85f,extent.z*.7f));
            require(std::isfinite(size)&&size>1e-6f,"bounds");
            fit=translate(scale(mat4(1),vec3(3.35f/size)),-vec3((low.x+high.x)*.5f,low.y,(low.z+high.z)*.5f));
        }
        for(size_t i=0;i<d->animations_count;i++){
            auto& anim=d->animations[i];float duration=0;
            require(anim.channels_count<8192,"channels");
            for(size_t j=0;j<anim.samplers_count;j++){
                auto& s=anim.samplers[j];require(s.input&&s.output,"sampler");
                duration=std::max(duration,read4(s.input,s.input->count-1).x);
            }
            std::string title=anim.name?anim.name:"Clip "+std::to_string(i+1);
            if(title.find("Idle")!=std::string::npos||title.find("idle")!=std::string::npos||title.find("待机")!=std::string::npos)idle=i;
            titles.push_back(title);durations.push_back(duration);
        }
        // A static GLB has no later sampler or joint reads. The GPU owns its
        // geometry now. Detach the non-owning cgltf buffer and free the copy.
        if(!d->animations_count && !d->skins_count){
            d->buffers[0].data=nullptr;
            d->bin=nullptr;
            d->json=nullptr;
            Bytes().swap(bytes);
        }
    }
    void animate(int id,float t,float fade){
        pose=rest;
        if(id>=0 && id<int(durations.size())){
            auto& a=doc->animations[id];
            for(size_t j=0;j<a.channels_count;j++){
                auto& ch=a.channels[j];
                if(!ch.target_node || ch.target_path==cgltf_animation_path_type_weights)continue;
                auto& sm=*ch.sampler;auto in=sm.input;
                int lo=0,hi=int(in->count)-1;
                while(hi-lo>1){int mid=(lo+hi)/2;if(read4(in,mid).x<t)lo=mid;else hi=mid;}
                float start=read4(in,lo).x,end=read4(in,hi).x;
                float u=end>start?clamp((t-start)/(end-start),0.f,1.f):0;
                if(sm.interpolation==cgltf_interpolation_type_step && u<1)u=0;
                bool cubic=sm.interpolation==cgltf_interpolation_type_cubic_spline;
                auto get=[&](int k){return read4(sm.output,cubic?3*k+1:k);};
                auto x=get(lo),y=get(hi),v=mix(x,y,u);
                if(cubic){
                    float h=u*u*(3-2*u);
                    v=mix(x,y,h)+(end-start)*u*(1-u)*((1-u)*read4(sm.output,3*lo+2)-u*read4(sm.output,3*hi));
                }
                auto& p=pose[index(ch.target_node)];
                if(ch.target_path==cgltf_animation_path_type_rotation){
                    auto q=cubic?normalize(make_quat(&v.x)):slerp(make_quat(&x.x),make_quat(&y.x),u);
                    p.q=slerp(p.q,q,fade);
                }else if(ch.target_path==cgltf_animation_path_type_scale)p.s=mix(p.s,vec3(v),fade);
                else p.p=mix(p.p,vec3(v),fade);
            }
        }
        update();
    }
};
