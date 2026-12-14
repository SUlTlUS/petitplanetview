#pragma once
#include "stage.hpp"
#include "shaders.hpp"
GLuint program(const char* vs,const char* fs){
    GLuint p=glCreateProgram();
    for(auto src:{vs,fs}){
        GLuint s=glCreateShader(src==vs?GL_VERTEX_SHADER:GL_FRAGMENT_SHADER);
        glShaderSource(s,1,&src,nullptr);glCompileShader(s);
        GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
        if(!ok){char log[2048];glGetShaderInfoLog(s,sizeof(log),nullptr,log);throw std::runtime_error(log);}
        glAttachShader(p,s);glDeleteShader(s);
    }
    glLinkProgram(p);GLint ok=0;glGetProgramiv(p,GL_LINK_STATUS,&ok);if(!ok){char log[2048];glGetProgramInfoLog(p,sizeof(log),nullptr,log);throw std::runtime_error(log);}
    return p;
}
struct Target {
    GLuint fbo=0,depth=0,rgb=0;
    int width=0,height=0;
    void clear(){
        glDeleteFramebuffers(1,&fbo);
        glDeleteTextures(1,&depth);
        glDeleteTextures(1,&rgb);
        depth=rgb=fbo=0;
        width=height=0;
    }
    ~Target(){clear();}
    void texture(GLuint& id,GLenum format,GLenum filter,GLenum attachment){
        glGenTextures(1,&id);glBindTexture(GL_TEXTURE_2D,id);
        glTexStorage2D(GL_TEXTURE_2D,1,format,width,height);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,filter);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,filter);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER,attachment,GL_TEXTURE_2D,id,0);
    }
    void prepare(int w,int h,bool shadow){
        if(w==width && h==height)return;
        clear();width=w;height=h;
        glGenFramebuffers(1,&fbo);
        glBindFramebuffer(GL_FRAMEBUFFER,fbo);
        texture(depth,GL_DEPTH_COMPONENT24,shadow?GL_LINEAR:GL_NEAREST,GL_DEPTH_ATTACHMENT);
        if(shadow){
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_COMPARE_MODE,GL_COMPARE_REF_TO_TEXTURE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_COMPARE_FUNC,GL_LEQUAL);
            const GLenum none=GL_NONE;
            glDrawBuffers(1,&none);glReadBuffer(GL_NONE);
        }else texture(rgb,GL_RGBA8,GL_LINEAR,GL_COLOR_ATTACHMENT0);
        require(glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE,"framebuffer");
        glBindTexture(GL_TEXTURE_2D,0);
    }
    void bind(){
        glBindFramebuffer(GL_FRAMEBUFFER,fbo);
        glViewport(0,0,width,height);
    }
};
struct Renderer : Stage {
    Target shadow,scene,glowX,glowY,mirror;
    GLuint bloom=program(screen,glowPass);
    GLuint art=program(vert,(string(common)+frag).c_str()),bg=program(screen,(string(common)+sky).c_str());
    GLuint fx=program(motes,sparkle),caster=program(vert,depthPass),post=program(screen,finish);
    ~Renderer(){for(auto s:{bg,art,fx,caster,post,bloom})glDeleteProgram(s);}
    bool snapshot(int w,int h,int iw,int ih,const unsigned char* data) override{
        GLuint fbo{},image{};
        glGenTextures(1,&image);
        glBindTexture(GL_TEXTURE_2D,image);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,iw,ih,0,GL_RGBA,GL_UNSIGNED_BYTE,data);
        glGenFramebuffers(1,&fbo);
        glBindFramebuffer(GL_READ_FRAMEBUFFER,fbo);
        glFramebufferTexture2D(GL_READ_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,image,0);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,0);
        auto p=crop(w,h,iw,ih);
        glBlitFramebuffer(p.x,ih-p.y,iw-p.x,p.y,0,0,w,h,GL_COLOR_BUFFER_BIT,GL_LINEAR);
        glBindFramebuffer(GL_FRAMEBUFFER,0);
        glDeleteFramebuffers(1,&fbo);
        glDeleteTextures(1,&image);
        return glGetError()==GL_NO_ERROR;
    }
    void objects(GLuint shader,const mat4& camera,float time,bool reflected=false){
        glUseProgram(shader);
        glUniformMatrix4fv(glGetUniformLocation(shader,"VP"),1,GL_FALSE,value_ptr(camera));
        glUniform1f(glGetUniformLocation(shader,"time"),time);
        glUniform1f(glGetUniformLocation(shader,"mirrorHeight"),reflected?waterY():0.f);
        glUniform3fv(glGetUniformLocation(shader,"expression"),1,value_ptr(expression));
        for(auto& p:packets){
            if(shader==caster && !p.cast)continue;
            glUniform1i(glGetUniformLocation(shader,"hero"),p.hero);
            glUniform1i(glGetUniformLocation(shader,"skin"),p.boneBase>=0);
            glUniform1i(glGetUniformLocation(shader,"prop"),p.prop);
            glUniform1i(glGetUniformLocation(shader,"kind"),p.kind);
            glUniform1i(glGetUniformLocation(shader,"textured"),p.texture!=0);
            glUniform1f(glGetUniformLocation(shader,"cut"),p.cutoff);
            glUniform4fv(glGetUniformLocation(shader,"diffuseColor"),1,value_ptr(p.diffuse));
            glUniformMatrix4fv(glGetUniformLocation(shader,"model"),1,GL_FALSE,value_ptr(p.model));
            glBindTexture(GL_TEXTURE_2D,p.texture);
            glBindVertexArray(p.mesh->vao);
            p.mesh->draw(shader,p.boneBase>=0?bones.data()+p.boneBase:nullptr,p.first,p.count);
        }
        glBindVertexArray(0);
    }
    void frame(int w,int h,float t,float yaw,float pitch,float zoom,int theme,bool full,int trigger) override{
        prepare(w,h,t,yaw,pitch,zoom,theme,full,trigger);
        glActiveTexture(GL_TEXTURE0);
        shadow.prepare(resolution,resolution,true);
        scene.prepare(sw,sh,false);
        if(reflections())mirror.prepare(rw(),rh(),false);
        else if(mirror.fbo)mirror.clear();
        glDisable(GL_BLEND);glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LESS);
        shadow.bind();
        glClear(GL_DEPTH_BUFFER_BIT);
        objects(caster,sunVP,t);
        glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,shadow.depth);
        glActiveTexture(GL_TEXTURE0);
        for(GLuint p:{art,bg}){
            glUseProgram(p);
            glUniform1i(glGetUniformLocation(p,"shadows"),1);
            glUniform1i(glGetUniformLocation(p,"economy"),economy);
            glUniform1i(glGetUniformLocation(p,"theme"),theme);
            glUniform1i(glGetUniformLocation(p,"place"),place);
            glUniformMatrix4fv(glGetUniformLocation(p,"sunVP"),1,GL_FALSE,value_ptr(sunVP));
            glUniform3fv(glGetUniformLocation(p,"haze"),1,value_ptr(haze));
            glUniform3fv(glGetUniformLocation(p,"lightColor"),1,value_ptr(lightColor));
            glUniform3fv(glGetUniformLocation(p,"lightDir"),1,value_ptr(dir));
            glUniform3fv(glGetUniformLocation(p,"eye"),1,value_ptr(eye));
            glUniform1f(glGetUniformLocation(p,"time"),t);
        }
        if(reflections()){
            mirror.bind();
            glClearColor(0,0,0,0);
            glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
            objects(art,vp,t,true);
            glUseProgram(bg);
        }
        scene.bind();
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        glUniform1i(glGetUniformLocation(bg,"reflectedScene"),0);
        glBindTexture(GL_TEXTURE_2D,mirror.rgb);
        glUniform3fv(glGetUniformLocation(bg,"top"),1,value_ptr(skyTop));
        glUniform1f(glGetUniformLocation(bg,"jump"),jump);
        glUniformMatrix4fv(glGetUniformLocation(bg,"inv"),1,GL_FALSE,value_ptr(inverse(vp)));
        glUniformMatrix4fv(glGetUniformLocation(bg,"VP"),1,GL_FALSE,value_ptr(vp));
        glDepthFunc(GL_LEQUAL);
        glDrawArrays(GL_TRIANGLES,0,3);
        glDepthFunc(GL_LESS);
        objects(art,vp,t);
        glDisable(GL_DEPTH_TEST);
        if(bloomOn()){
            int gw=std::max(1,sw/4),gh=std::max(1,sh/4);
            glowX.prepare(gw,gh,false);glowY.prepare(gw,gh,false);
            glUseProgram(bloom);
            for(bool mask:{true,false}){
                (mask?glowX:glowY).bind();
                glUniform2f(glGetUniformLocation(bloom,"stepUV"),mask?1.f/gw:0.f,mask?0.f:1.f/gh);
                glUniform1i(glGetUniformLocation(bloom,"mask"),mask);
                glBindTexture(GL_TEXTURE_2D,mask?scene.rgb:glowX.rgb);
                glDrawArrays(GL_TRIANGLES,0,3);
            }
        }
        glBindFramebuffer(GL_FRAMEBUFFER,0);
        glViewport(0,0,w,h);
        glActiveTexture(GL_TEXTURE3);glBindTexture(GL_TEXTURE_2D,glowY.rgb);
        glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,scene.depth);
        glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,scene.rgb);
        glUseProgram(post);
        glUniform1i(glGetUniformLocation(post,"zBuffer"),1);
        glUniform1i(glGetUniformLocation(post,"glowTex"),3);
        glUniform1i(glGetUniformLocation(post,"economy"),economy);
        glUniform1i(glGetUniformLocation(post,"theme"),theme);
        glUniform1i(glGetUniformLocation(post,"place"),place);
        glUniform2f(glGetUniformLocation(post,"pixel"),1.f/sw,1.f/sh);
        glUniform1i(glGetUniformLocation(post,"inkOn"),outlines);
        glDrawArrays(GL_TRIANGLES,0,3);
        glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(fx);
        glUniform1f(glGetUniformLocation(fx,"time"),t);
        glUniform1f(glGetUniformLocation(fx,"ratio"),h/930.f);
        if(place!=2)glDrawArrays(GL_POINTS,0,46);
        if(patting()){
            glUniform1f(glGetUniformLocation(fx,"affection"),elapsed);
            glUniformMatrix4fv(glGetUniformLocation(fx,"VP"),1,GL_FALSE,value_ptr(vp*boat));
            glDrawArrays(GL_POINTS,46,5);
        }
    }
};
