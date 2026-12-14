#pragma once
#include "scene.h"
#include <SDL.h>
#ifdef __APPLE__
#define GL_SILENCE_DEPRECATION
#include <OpenGL/gl3.h>
#else
#include <GL/glew.h>
#endif
extern "C" {
#include "xr/vr_math.h"
#ifdef FRAME_XR
#include "xr/vr_gl.h"
#include "xr/vr_xr.h"
#endif
}

namespace t25 {
struct Renderer {
    GLuint program,vao,vbo,tex[4],fbo,laserArray,laserBuffer;
    Ray hand{};
    Scene::LaneLight light{};
    int tick=0;
    int sizes[4]{};
    vr_recentre_t anchor{};
    std::vector<Batch> batches;
    GLint flight=0,hud=0,skyEnd=0;
    Scene desktop;
    bool valid=false;
    static GLuint shader(GLenum type,const char* source){
        GLuint id=glCreateShader(type);glShaderSource(id,1,&source,nullptr);glCompileShader(id);
        GLint ok;glGetShaderiv(id,GL_COMPILE_STATUS,&ok);
        if(!ok){char log[2048];glGetShaderInfoLog(id,sizeof log,nullptr,log);throw std::runtime_error(log);}
        return id;
    }
    Renderer(){
        program=glCreateProgram();
        glAttachShader(program,shader(GL_VERTEX_SHADER,R"(#version 150
            in vec3 position,colour;
            in float feather;
            out vec3 tint,world;
            out float edge;
            uniform mat3 rotation;
            uniform vec3 eye;
            uniform mat4 projection;
            uniform int pass;
            void main(){
                tint=colour;
                world=position;
                edge=feather;
                gl_Position=projection*vec4(transpose(rotation)*(position-eye),1.);
            })"));
        glAttachShader(program,shader(GL_FRAGMENT_SHADER,R"(#version 150
            in vec3 tint,world;
            in float edge;
            out vec4 pixel;
            uniform sampler2D sky,game,effect,surface;
            uniform int pass;
            uniform float skyGain;
            uniform vec2 limits;
            void main(){
                if(pass==0){
                    vec3 c=tint.z>.5?texture(effect,tint.xy).rgb:texture(sky,tint.xy).rgb;
                    pixel=vec4(c*skyGain,1.);
                }else if(pass==1){
                    if(limits.x>=0.){
                        vec2 uv=.5+world.xy*(-1.65/world.z)*vec2(.5,-.666667);
                        if(uv.x<0. || uv.x>1. || uv.y<limits.x || uv.y>=limits.y)discard;
                    }
                    if(edge>1.5){
                        vec3 c=texture(surface,tint.xy).rgb;
                        pixel=vec4(c,max(max(c.r,c.g),c.b));
                        return;
                    }
                    float a=1.-smoothstep(.48,1.,abs(edge));
                    pixel=vec4(tint*a,a*max(max(tint.r,tint.g),tint.b));
                }else if(pass==3){
                    pixel=vec4(tint*(1.-smoothstep(.18,1.,abs(edge))),0.);
                }else{
                    vec3 c=texture(game,tint.xy).rgb;
                    pixel=vec4(c,max(max(c.r,c.g),c.b));
                }
            })"));
        glBindAttribLocation(program,0,"position");glBindAttribLocation(program,1,"colour");
        glBindAttribLocation(program,2,"feather");
        glLinkProgram(program);GLint ok;glGetProgramiv(program,GL_LINK_STATUS,&ok);
        if(!ok){char log[2048];glGetProgramInfoLog(program,sizeof log,nullptr,log);throw std::runtime_error(log);}
        glUseProgram(program);
        auto layout=[](GLuint& array,GLuint& buffer){
            glGenVertexArrays(1,&array);glBindVertexArray(array);
            glGenBuffers(1,&buffer);glBindBuffer(GL_ARRAY_BUFFER,buffer);
            for(int i=0;i<2;i++){
                glEnableVertexAttribArray(i);
                glVertexAttribPointer(i,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)(uintptr_t(i)*3*sizeof(float)));
            }
            glEnableVertexAttribArray(2);
            glVertexAttribPointer(2,1,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)offsetof(Vertex,edge));
        };
        layout(laserArray,laserBuffer);layout(vao,vbo);
        glGenTextures(4,tex);glGenFramebuffers(1,&fbo);
        for(int i=0;i<4;i++){
            glActiveTexture(GL_TEXTURE0+i);glBindTexture(GL_TEXTURE_2D,tex[i]);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,i?GL_CLAMP_TO_EDGE:GL_MIRRORED_REPEAT);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            glUniform1i(loc(i==0?"sky":i==1?"game":i==2?"effect":"surface"),i);
        }
    }
    GLint loc(const char* name){return glGetUniformLocation(program,name);}
    void upload(Game& game){desktop.build(game);upload(desktop);}
    void upload(const Scene& scene){
        auto update=[&](int i,int width,const std::vector<uint32_t>& pixels){
            if(pixels.empty())return;
            int height=int(pixels.size()/width);
            glActiveTexture(GL_TEXTURE0+i);
            if(sizes[i]!=width){
                glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,width,height,0,GL_BGRA,GL_UNSIGNED_BYTE,pixels.data());
                sizes[i]=width;
            }else glTexSubImage2D(GL_TEXTURE_2D,0,0,0,width,height,GL_BGRA,GL_UNSIGNED_BYTE,pixels.data());
        };
        if(scene.skyEnd){
            update(0,scene.skyWidth,scene.background);
            if(scene.stats[6]+scene.stats[7])update(2,scene.skyWidth,scene.effect);
        }
        update(1,scene.width,scene.screen);
        update(3,384,scene.surface);
        glUniform1f(loc("skyGain"),scene.gain);
        light=scene.light;tick=scene.tick;
        if(scene.testHand.valid())hand=scene.testHand;
        batches=scene.batches;
        flight=scene.flight;
        hud=scene.hud;
        skyEnd=scene.skyEnd;
        glBufferData(GL_ARRAY_BUFFER,sizeof(Vertex)*scene.mesh.size(),scene.mesh.data(),GL_STREAM_DRAW);
        valid=true;
    }
    // Aim and lane geometry come from the same game tick for both eyes.
    // The width of the beam faces each eye, but its endpoint never moves
    // with the claw as the claw crosses the intervening lanes.
    void laser(Vector eye){
        Vector goal=light.centre();
        if(!hand.valid() || goal.z>=0 || (goal-hand.hand).length()<.16f)return;
        Vertex vertices[96];unsigned n=0;
        auto vertex=[](Vector p,Vector c,float feather){
            return Vertex{p.x,p.y,p.z,c.x,c.y,c.z,feather};
        };
        auto quad=[&](Vertex a,Vertex b,Vertex c,Vertex d){
            for(auto v:{a,b,c,c,d,a})vertices[n++]=v;
        };
        auto stroke=[&](Vector a,Vector b,float width,Vector ca,Vector cb){
            Vector path=b-a,v=eye-a;
            Vector side{path.y*v.z-path.z*v.y,path.z*v.x-path.x*v.z,path.x*v.y-path.y*v.x};
            float len=side.length();
            if(len<.00001f)return;
            side=side*(width/len);
            quad(vertex(a-side,ca,-1),vertex(a+side,ca,1),
                 vertex(b+side,cb,1),vertex(b-side,cb,-1));
        };
        float t=tick*.035f;
        Vector tint{.57f+.4f*std::cos(t),.57f+.4f*std::cos(t-2.094f),.57f+.4f*std::cos(t+2.094f)};
        Vector core=tint*.55f+Vector{.29f,.62f,.68f};
        Vector a=light.left,b=light.right;
        if(light.backLeft.z<0 && light.backRight.z<0){
            auto c=a+(light.backLeft-a)*.47f,d=b+(light.backRight-b)*.47f;
            quad(vertex(a,core*.38f,-1),vertex(b,core*.38f,1),
                 vertex(d,{},1),vertex(c,{},-1));
            stroke(a,c,.006f,core*.78f,{});
            stroke(b,d,.006f,core*.78f,{});
        }
        // A soft lip and a brighter centre stay visible when the claw lands.
        stroke(a,b,.024f,core*.26f,core*.26f);
        stroke(a,b,.0055f,core,core);
        auto half=(b-a)*.13f;
        stroke(goal-half,goal+half,.012f,core,core);
        auto path=goal-hand.hand;
        for(float width:{.0055f,.0019f}){
            Vector c=tint*(width>.003f?.15f:.88f);
            auto start=hand.hand+path*.02f,mid=hand.hand+path*.10f;
            stroke(start,mid,width,{},c);
            stroke(mid,goal,width,c,core);
        }
        glBindVertexArray(laserArray);glBindBuffer(GL_ARRAY_BUFFER,laserBuffer);
        glBufferData(GL_ARRAY_BUFFER,n*sizeof(Vertex),vertices,GL_STREAM_DRAW);
        glUniform1i(loc("pass"),3);
        glDrawArrays(GL_TRIANGLES,0,n);
        glBindVertexArray(vao);glBindBuffer(GL_ARRAY_BUFFER,vbo);
    }
    void eye(const vr_view_t& v,int x,int w,int h){
        glViewport(x,0,w,h);
        float yaw[4],orient[4],r[9],base[9],offset[3],e[3],proj[16];
        vr_quat_from_yaw(-anchor.yaw,yaw);vr_quat_mul(yaw,v.pose.orientation,orient);
        vr_mat3_from_quat(orient,r);vr_mat3_from_quat(yaw,base);
        for(int i=0;i<3;i++)offset[i]=v.pose.position[i]-anchor.origin[i];
        vr_mat3_mulv(base,offset,e);vr_projection_fov(v.fov,.05f,50,proj);
        glUniformMatrix3fv(loc("rotation"),1,GL_FALSE,r);
        glUniformMatrix4fv(loc("projection"),1,GL_FALSE,proj);
        glUniform3fv(loc("eye"),1,e);
        glClearColor(0,0,0,1);
        glEnable(GL_SCISSOR_TEST);
        glScissor(x,0,w,h);
        glClear(GL_COLOR_BUFFER_BIT);
        glDisable(GL_SCISSOR_TEST);
        if(!valid)return;
        if(skyEnd){
            glUniform1i(loc("pass"),0);
            glDrawArrays(GL_TRIANGLES,0,skyEnd);
        }
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
        glUniform1i(loc("pass"),1);
        for(auto batch:batches){
            glUniform2f(loc("limits"),batch.top,batch.bottom);
            glDrawArrays(GL_TRIANGLES,batch.first,batch.count);
        }
        if(flight<hud){
            glUniform1i(loc("pass"),3);
            glDrawArrays(GL_TRIANGLES,flight,hud-flight);
        }
        laser({e[0],e[1],e[2]});
        glUniform1i(loc("pass"),2);
        if(hud>=0)glDrawArrays(GL_TRIANGLES,hud,6);
        glDisable(GL_BLEND);
    }
};
}
