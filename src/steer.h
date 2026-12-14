#pragma once
#include "beam.h"
#include "game_memory.h"
#include <limits>
#include <optional>

namespace t25 {
struct Vector {
    float x=0,y=0,z=0;
    Vector operator+(Vector v)const{return {x+v.x,y+v.y,z+v.z};}
    Vector operator-(Vector v)const{return {x-v.x,y-v.y,z-v.z};}
    Vector operator*(float k)const{return {x*k,y*k,z*k};}
    float dot(Vector v)const{return x*v.x+y*v.y+z*v.z;}
    float length()const{return std::sqrt(dot(*this));}
};
struct Ray {
    Vector hand{},dir{};
    bool valid()const{return dir.z<-.05f && hand.z> -1.25f;}
    Vector at(float z)const{return hand+dir*((z-hand.z)/dir.z);}
};

// Display samples can arrive twice per game tick. Bridge a brief optical
// occlusion using the last real pose, without extrapolating the hand.
struct HandSamples {
    Ray previous{};
    int64_t stamp=0;
    Ray sample(Ray measured,int64_t now){
        if(measured.valid()){previous=measured;stamp=now;return measured;}
        if(measured.dir.dot(measured.dir)==0 && now>=stamp && now-stamp<=65000000)
            return previous;
        previous={};
        return {};
    }
};

struct Rail {
    std::array<Vector,23> edge{},back{};
    std::array<uint16_t,22> colour{};
    Vector ship{};
    int count=0,wave=-1;
    bool loop=false;
    Vector middle(int i)const{return (edge[i]+edge[i+1])*.5f;}
    static Rail read(const Pages& pages,const tempest2000::GameMemory& m,int width){
        auto c=m.read_long(0xcb08);
        if(width<=0 || !c || c>=tempest2000::GameMemory::ram_size-64 ||
           m.read_long(0xe326)!=0x80c960 || m.read_word(0xe9b6) || m.read_word(0xe854) ||
           m.read_word(0xe382) || m.read_word(c+54)!=16 || m.read_word(c+50))return {};
        int lanes=m.read_word(0xc990),player=m.read_word(c+16);
        bool closed=m.read_word(0xdb3e)!=0;
        if(lanes<1 || lanes+!closed>22 || player>=lanes)return {};
        for(auto slice:pages.rows){
            auto& rim=pages.rim[slice.page];
            auto world=[&](Point p){
                float d=webDepth(p.z);
                return Vector{((p.x+slice.x+.5f)*2/width-1)*d/1.65f,
                              (119.5f-p.y-slice.y)*d/(160*1.65f),-d};
            };
            Rail r;
            r.wave=m.read_word(0x83ee);r.count=lanes;r.loop=closed;
            bool full=true;
            for(int i=0;i<=lanes;i++){
                int node=closed && i==lanes?0:i;
                auto p=rim.nodes[node];
                if(p.z<=0){full=false;break;}
                r.edge[i]=world(p);
                if(rim.back[node].z>0)r.back[i]=world(rim.back[node]);
            }
            if(!full)continue;
            int edge=0;
            for(auto& d:pages.shown[slice.page])if((d.kind==Shape::Beam || d.kind==Shape::Web) && edge<lanes)
                r.colour[edge++]=d.a.cry|0xff;
            for(int i=edge;i<lanes;i++)r.colour[i]=edge?r.colour[i%edge]:0x8fff;
            r.ship=rim.claw.z>0?world(rim.claw):r.middle(player);
            return r;
        }
        return {};
    }
    int nearest(Ray ray,int last=-1)const{
        if(!ray.valid())return -1;
        // Work on the same plane as the hand movement threshold. Compare
        // lane segments there, including the tilted ends of a web.
        auto project=[&](Vector p){
            return ray.hand+(p-ray.hand)*((1.65f+ray.hand.z)/std::max(.05f,ray.hand.z-p.z));
        };
        Vector point=ray.at(-1.65f);
        // Only initial acquisition needs to be near the web. Once the
        // laser is on, an overshoot is still a direction to steer in.
        if(last>=count)last=-1;
        const float reach=last>=0?std::numeric_limits<float>::max():.86f;
        // On a closed loop the whole wedge above and below a lane should
        // select it. Trace out from the moving hub to the rim. Retain a
        // small neutral centre where a direction would be ambiguous.
        if(loop && count>=3){
            Vector hub{};
            for(int i=0;i<count;i++)hub=hub+project(edge[i])*(1.f/count);
            auto dir=point-hub;
            float radius=dir.length();
            if(radius<.065f)return last;
            auto cross=[](Vector a,Vector b){return a.x*b.y-a.y*b.x;};
            float best=reach;
            Vector intersection=point;
            for(int i=0;i<count;i++){
                auto a=project(edge[i])-hub,b=project(edge[i+1])-hub;
                float det=cross(dir,b-a);
                if(std::abs(det)<1e-6f)continue;
                float t=cross(a,b)/det,u=cross(a,dir)/det;
                float gap=std::abs(t-1)*radius;
                if(t>0 && u>=0 && u<=1 && gap<best){
                    best=gap;intersection=hub+dir*t;
                }
            }
            point=intersection;
        }
        float best=last>=0?reach:reach*reach;
        int target=-1;
        for(int i=0;i<count;i++){
            auto a=project(edge[i]),v=project(edge[i+1])-a;
            float u=std::clamp((point-a).dot(v)/std::max(1e-6f,v.dot(v)),0.f,1.f);
            auto gap=a+v*u-point,centre=a+v*.5f-point;
            // Use squared gaps so vertical overshoot on an open web
            // doesn't increase the sideways travel to the next lane.
            float score=gap.dot(gap)+.012f*centre.dot(centre);
            if(last==i)score-=std::min(.000225f,v.dot(v)*.0064f);
            if(score<best){best=score;target=i;}
        }
        return target;
    }
};

// Feed the cartridge's own velocity hook. It advances the claw, handles
// jumps and collisions, and accepts ordinary pad input on a null result.
struct Pilot final:tempest2000::ClawInput {
    int selected=-1,wave=-1;
    bool armed=false;
    Vector last{};
    void update(const Rail& rail,Ray ray,bool manual){
        if(!rail.count || wave!=rail.wave || !ray.valid() || manual){
            selected=-1;wave=rail.wave;
            armed=rail.count && ray.valid();
            if(armed)last=ray.at(-1.65f);
            return;
        }
        auto tip=ray.at(-1.65f);
        if(!armed){last=tip;armed=true;return;}
        // Only real hand motion can select another lane during camera pans.
        if((tip-last).length()<(selected<0?.014f:.007f))return;
        selected=rail.nearest(ray,selected);
        last=tip;
    }
    static int32_t speed(float position,int target,int count,bool loop,double units){
        double error=target+.5-position;
        if(loop && std::abs(error)>count*.5)error+=error>0?-count:count;
        if(std::abs(error)<.008)return 0;
        // The cartridge wraps just the fractional part of a crossing.
        // Land in the first lane across a seam even on a long timer step.
        if(loop)error=std::clamp(error,-double(position)-.5,count+.5-position);
        double rate=error/std::max(1.,units);
        return int32_t(std::clamp(rate,-.9375,.9375)*65536.);
    }
    using Memory=tempest2000::GameMemory;
    std::optional<int32_t> velocity(const Memory& m,tempest2000::GameAddress claw)override{
        return velocity_over(m,claw,1);
    }
    std::optional<int32_t> velocity_over(const Memory& m,tempest2000::GameAddress claw,double units)override{
        if(selected<0 || m.read_word(0x83ee)!=wave || m.read_long(0xcb08)!=claw ||
           m.read_long(0xe326)!=0x80c960 || m.read_word(0xe854) || m.read_word(0xe9b6) ||
           m.read_word(0xe382) || m.read_word(claw+50))return {};
        int n=m.read_word(0xc990);
        if(selected>=n)return {};
        return speed(m.read_long(claw+16)/65536.f,selected,n,m.read_word(0xdb3e)!=0,units);
    }
};
}
