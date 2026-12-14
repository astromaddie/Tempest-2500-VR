#pragma once
#include "steer.h"
#include "framebuffer_colour.h"
#include "vlm_space.h"

namespace t25 {
// Keep a short history of the actual light machine and cartridge writes.
// Advance here, once per game tick, even when the worker skips a picture.
struct Flights {
    struct Light {float x,y,depth; uint32_t rgb;float dx=0,dy=0;};
    struct Spark {
        Vector start,velocity;
        uint32_t rgb;
        int age,life;
        Vector position(float t)const{
            auto p=start+velocity*t;
            // Route near passes around the viewer. Use the trajectory as
            // the fallback direction for a burst at the exact centre.
            float u=std::clamp((p.z+1.65f)/1.65f,0.f,1.f);
            if(u>0 && velocity.z>0){
                auto crossing=start-velocity*(start.z/velocity.z);
                float r=std::hypot(crossing.x,crossing.y);
                if(r<1.1f){
                    float bend=u*u*(3-2*u)*(1.1f-r);
                    auto v=r<.001f?velocity:crossing;
                    float k=bend/std::max(.001f,std::hypot(v.x,v.y));
                    p.x+=k*v.x;p.y+=k*v.y;
                }
            }
            return p;
        }
    };
    std::vector<Spark> sparks;
    Rail previous;
    void shell(const Pages::Birth& b,Slice slice,int width){
        float d=webDepth(b.centre.z);
        Vector origin{((b.centre.x+slice.x+.5f)*2/width-1)*d/1.65f,
                      (119.5f-b.centre.y-slice.y)*d/(160*1.65f),-d};
        // Equal areas on a sphere. Keep a forward impulse so the leading
        // sparks cross the web while the back of the shell recedes.
        for(int i=0;i<54 && sparks.size()<1536;i++){
            float a=b.phase+i*2.39996323f,z=(i+.5f)/27-1,r=std::sqrt(1-z*z);
            float speed=.041f+.003f*((i*7)%9);
            Vector velocity{r*std::sin(a)*speed,r*std::cos(a)*speed,.027f+z*speed};
            sparks.push_back({origin,velocity,tempest2000::palette()[b.centre.cry],0,62+i%17});
        }
    }
    void sweep(const Rail& rail){
        if(!rail.count)return;
        if(previous.count && previous.wave!=rail.wave){
            // The outgoing rim breaks into successive waves at the new web.
            for(int i=0;i<previous.count;i++)for(int j=0;j<12 && sparks.size()<1536;j++){
                float t=j/12.f;
                auto v=previous.edge[i]*(1-t)+previous.edge[i+1]*t;
                sparks.push_back({v,{v.x*.025f,v.y*.025f,.048f+.008f*(j%3)},
                                  tempest2000::palette()[previous.colour[i]],0,74});
            }
        }
        previous=rail;
    }
    struct Exposure {
        std::vector<Light> lights;
        int born=0;
    };
    static constexpr int interval=10,lifetime=100;
    std::array<Exposure,lifetime/interval> history;
    int clock=0;

    void advance(const std::vector<uint32_t>& image,const vlm_space::Field& field,
                 int w,const Pages& pages,int width,bool combat,float gain,bool paused,const Rail& rail,bool travel){
        const auto& ranges=field.ranges;
        if(gain<=0){
            for(auto& e:history)e.lights.clear();
            clock=0;sparks.clear();
            return;
        }
        if(paused)return;
        for(auto& p:sparks)++p.age;
        std::erase_if(sparks,[](const Spark& p){return p.age>=p.life;});
        if(combat){
            sweep(rail);
            for(const auto& b:pages.births)for(auto slice:pages.rows){
                float y=b.centre.y+slice.y;
                if(slice.page==b.page && y>=slice.first && y<slice.end){
                    shell(b,slice,width);break;
                }
            }
        }
        if(++clock%interval)return;
        auto& e=history[clock/interval%history.size()];
        e.born=clock;
        e.lights.clear();
        if((!combat && !travel) || ranges.size()!=image.size())return;

        // Sample each region's brightest surviving mark. Prefer fresh plots
        // to the decaying canvas, retaining feedback-only patterns as well.
        for(int top=0;top<238;top+=10)for(int left=0;left<w;left+=10){
            int peak=48,at=-1;
            for(int y=top;y<std::min(top+10,238);++y){
                for(int x=left;x<std::min(left+10,w);++x){
                    int i=y*w+x;
                    auto c=image[i];
                    if(!c)continue;
                    int intensity=std::max({c>>16&255,c>>8&255,c&255});
                    int score=intensity+(ranges[i]?96:0);
                    if(!field.layers.empty() && ranges[i] && field.layers[i].age<=1)score+=72;
                    if(score>peak){at=i;peak=score;}
                }
            }
            if(at<0)continue;
            auto d=ranges[at];
            float depth=!d?4.4f:d==vlm_space::model?3.6f:2.4f+2.f*d/(200.f+d);
            auto layer=field.layers.empty()?vlm_space::Field::Layer{}:field.layers[at];
            float motion=.8f/std::max(12.f,std::hypot(float(layer.dx),float(layer.dy)));
            e.lights.push_back({((at%w+.5f)/w-.5f)*2.7f,(119.5f-at/w)/120,depth,image[at],
                                motion*layer.dx,-motion*layer.dy});
        }
        // Bursts keep their source colour and the exact scanout offsets.
        // Leave shots, sprites, the web and the HUD in cartridge order.
        std::array<bool,48*30> occupied{};
        int bursts=0;
        for(auto slice:pages.rows)for(auto& draw:pages.shown[slice.page]){
            if(draw.kind!=Shape::Particle || bursts>=96)continue;
            float x=draw.a.x+slice.x+draw.size*.5f,y=draw.a.y+slice.y+draw.size*.5f;
            if(x<0 || x>=width || y<slice.first || y>=slice.end)continue;
            auto& cell=occupied[int(48*x/width)+48*(int(y)/8)];
            if(cell)continue;
            cell=true;
            ++bursts;
            float depth=std::max(.95f,webDepth(draw.a.z)-draw.lift);
            e.lights.push_back({(x/width-.5f)*2*depth/1.65f,(120-y)/160*depth/1.65f,
                                depth,tempest2000::palette()[draw.a.cry]});
        }
    }
};
}
