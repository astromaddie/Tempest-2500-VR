#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cmath>
#include <vector>

namespace t25 {
struct Point {float x,y,z; uint16_t cry;};
inline float webDepth(float divisor){
    return 1.65f*std::clamp(1.f+.68f*(1.f-120.f/std::max(divisor,.001f)),.84f,1.75f);
}
enum class Shape {Beam, Lane, Model, Sprite, Particle, Star, Surface, Web};
struct Primitive {Shape kind; Point a,b{},c{}; float size=1,lift=0;};
// Departure, hyperspace, approach and the rotating web at life start.
inline bool webFlight(uint32_t routine){
    return routine==0x80d474 || routine==0x80d4d4 || routine==0x80d518 || routine==0x80c7ee;
}

// Keep the original raster in RAM. Tag only the writes for which we have a
// replacement, including its final CRY value so later HUD writes win.
struct Rim {
    std::array<Point,22> nodes{},back{};
    Point claw{};
};
struct Page {
    Rim rim;
    std::vector<Primitive> draws;
    std::vector<Point> stars;
    float spacing=0;
    std::vector<uint16_t> ink,surface;
    void strip(unsigned row,float top,float bottom){
        if(surface.empty())surface.resize(384*280);
        draws.push_back({Shape::Surface,{0,float(row),top,0},{384,float(row+1),bottom,0}});
    }
    void paint(unsigned x,unsigned y,uint16_t colour){
        ink[y*384+x]=surface[y*384+x]=colour;
    }
    void clear(){
        rim={};
        draws.clear();
        stars.clear();
        spacing=0;
        surface.clear();
        ink.assign(384*280,0);
    }
    void mark(unsigned x,unsigned y,uint16_t colour){
        if(x<384 && y<280)ink[y*384+x]=colour;
    }
    template<class T>
    bool triangle(Shape shape,T a,T b,T c,float za,float zb,float zc,unsigned colour){
        auto point=[&](T v,float z){
            return Point{float(int32_t(v.x)),float(int32_t(v.y)),z,
                         uint16_t((colour<<8)|((v.intensity>>8)&255))};
        };
        auto p=point(a,za),q=point(b,zb),r=point(c,zc);
        if(za<=0 || zb<=0 || zc<=0 || (q.x-p.x)*(r.y-p.y)==(q.y-p.y)*(r.x-p.x))return false;
        draws.push_back({shape,p,q,r});
        return true;
    }
    template<class T>
    bool beam(T a,T b,T beforeA,T beforeB,float za,float zb,unsigned colour,unsigned copies){
        if(a.x==b.x && a.y==b.y)return false;
        // Clip the projected segment in the cartridge, interpolating reciprocal
        // depth along its major axis. Behind-camera vertices hit the near plane.
        float dx=float(int32_t(beforeB.x-beforeA.x)),dy=float(int32_t(beforeB.y-beforeA.y));
        auto point=[&](T v){
            float t=std::abs(dx)>std::abs(dy)?float(int32_t(v.x-beforeA.x))/dx:
                    (dy?float(int32_t(v.y-beforeA.y))/dy:0);
            float inv=std::lerp(1/std::max(1.f,za),1/std::max(1.f,zb),std::clamp(t,0.f,1.f));
            return Point{float(v.x),float(v.y),1/inv,uint16_t((colour<<8)|((v.intensity>>16)&255))};
        };
        draws.push_back({Shape::Beam,point(a),point(b),{},float(copies)});
        return true;
    }
};
struct Slice {int page,x,y,first,end;};
struct Pages {
    // A kill starts one expanding shell. It may outlive its source page.
    struct Birth {Point centre;int page;float phase;};
    std::vector<Birth> births,pending[2];
    Page page[2];
    Rim rim[2];
    std::vector<Slice> rows;
    std::vector<Primitive> shown[2];
    std::vector<Point> stars[2];
    float spacing[2]{};
    uint16_t flash=0;
    std::vector<uint16_t> surface[2];
    static int index(unsigned fb){return fb==0x100000?0:fb==0x134800?1:-1;}
    Page* find(unsigned fb){
        int i=index(fb);
        return i>=0 && !page[i].ink.empty()?&page[i]:nullptr;
    }
    void clear(unsigned fb){
        if(int i=index(fb);i>=0){page[i].clear();pending[i].clear();}
    }
    void begin(uint16_t background=0){
        flash=background;
        rows.clear();rim[0]=rim[1]={};
        for(auto& list:shown)list.clear();
        for(auto& list:stars)list.clear();
        for(auto& data:surface)data.clear();
    }
    // Resolve each contiguous run of scanlines, including partial pages and
    // repeated displays. No geometry is inherited from an absent page.
    Page* scan(unsigned data,int row,int x){
        if(data<0x100000 || data>=0x169000)return nullptr;
        int i=data>=0x134800;
        unsigned relative=data-(i?0x134800:0x100000);
        if(page[i].draws.empty())return nullptr;
        x-=int(relative%768)/2;
        int y=row-int(relative/768);
        if(shown[i].empty()){
            // The cartridge draws into the other buffer. Launch exactly
            // once, when this page first reaches the object processor.
            births.insert(births.end(),pending[i].begin(),pending[i].end());
            pending[i].clear();
            rim[i]=page[i].rim;
            shown[i]=page[i].draws;
            stars[i]=page[i].stars;
            spacing[i]=page[i].spacing;
            surface[i]=page[i].surface;
        }
        if(!rows.empty()){
            auto& last=rows.back();
            if(last.page==i && last.x==x && last.y==y && last.end==row){
                last.end++;
                return &page[i];
            }
        }
        rows.push_back({i,x,y,row,row+1});
        return &page[i];
    }
    int count(Shape shape)const{
        int n=0;
        for(auto& list:shown)for(auto& d:list)n+=d.kind==shape;
        return n;
    }
};
inline thread_local Pages* sink=nullptr;
inline Page* target(unsigned fb){return sink?sink->find(fb):nullptr;}
inline void stamp(unsigned fb,unsigned x,unsigned y,float depth,uint16_t colour,unsigned w,Shape kind,float lift=0){
    if(depth<=0 || !colour || x+w>384 || y+w>280)return;
    if(auto p=target(fb)){
        p->draws.push_back({kind,{float(x),float(y),depth,colour},{},{},float(w),lift});
        for(unsigned v=0;v<w;++v)for(unsigned u=0;u<w;++u)p->mark(x+u,y+v,colour);
    }
}
}
