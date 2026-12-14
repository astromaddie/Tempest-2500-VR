#pragma once
#include "game.h"

namespace t25 {
struct Vertex{float x,y,z,r,g,b,edge=0;};
struct Batch {int first,count;float top,bottom;};
// Immutable after publication. The two eyes consume the same scene and
// the simulation can prepare the next picture while the compositor runs.
struct Scene {
    std::vector<uint32_t> screen,background,effect,surface;
    int width=0,skyWidth=0,skyEnd=0,tick=0,wave=0;
    std::array<int,9> stats{};
    float gain=0;
    std::vector<Vertex> mesh;
    std::vector<Batch> batches;
    int flight=0,hud=0;
    Vector ship{};
    struct LaneLight {
        Vector left,right,backLeft,backRight;
        Vector centre()const{return (left+right)*.5f;}
    } light{};
    Ray testHand{};
    void build(const Game& game){
        mesh.clear();
        batches.clear();
        skyEnd=0;
        gain=game.gain*(game.visualizer?1.f:.36f);
        screen=game.screen;
        width=game.width;
        skyWidth=game.vlm.Width();
        tick=game.ticks;
        wave=game.wave;
        int lane=game.pilot.selected;
        const auto& rim=game.rail;
        bool aiming=lane>=0 && lane<rim.count && game.pilot.wave==rim.wave;
        ship=aiming?rim.ship:Vector{};
        light=aiming?LaneLight{rim.edge[lane],rim.edge[lane+1],rim.back[lane],rim.back[lane+1]}:LaneLight{};
        testHand=game.demoHand?game.hand:Ray{};
        stats={};
        surface.clear();
        for(int i=0;i<2;i++)if(!game.pages.surface[i].empty()){
            surface.resize(384*560);
            size_t k=i*384*280;
            for(auto pixel:game.pages.surface[i])surface[k++]=palette()[pixel];
        }
        if(gain>0)environment(game);
        if(game.visualizer){flight=hud=-1;return;}
        if(game.pages.flash)warpFlash(game.pages.flash);
        // On a partial scan keep just one continuous web, using the offset
        // from the largest strip. The HUD and other objects stay per strip.
        const auto& rows=game.pages.rows;
        auto primary=std::max_element(rows.begin(),rows.end(),[](Slice a,Slice b){
            return a.end-a.first<b.end-b.first;
        });
        for(const auto& slice:rows){
            int start=int(mesh.size());
            const auto& draws=game.pages.shown[slice.page];
            bool departing=game.pages.spacing[slice.page]>0;
            bool wrap=false;
            auto flush=[&]{
                int end=int(mesh.size());
                if(end>start)batches.push_back({start,end-start,wrap?-1.f:slice.first/240.f,slice.end/240.f});
                start=end;
            };
            for(auto& d:draws){
                bool web=d.kind==Shape::Web;
                // The solid panels fade while the outline expands.
                bool unmasked=web || (departing && d.kind==Shape::Lane);
                if(unmasked && &slice!=&*primary)continue;
                if(unmasked!=wrap){flush();wrap=unmasked;}
                if(web){
                    stats[0]++;
                    flyThrough(d,slice);
                }else{
                    stats[d.kind==Shape::Surface?8:int(d.kind)]++;
                    append(d,slice,game.width);
                }
            }
            flush();
        }
        flight=int(mesh.size());
        if(gain>0 && !game.flat)lights(game);
        hud=int(mesh.size());
        // Preserve the angular size of the source picture on the closer HUD.
        const float z=rows.empty()?1.65f:1.32f;
        auto corner=[&](float u,float v){
            return Vertex{(u-.5f)*2*z/1.65f,(.5f-v)*1.5f*z/1.65f,-z,u,v,0};
        };
        quad(corner(0,0),corner(1,0),corner(1,1),corner(0,1));
    }
    void quad(Vertex a,Vertex b,Vertex c,Vertex d){
        mesh.insert(mesh.end(),{a,b,c,c,d,a});
    }
    // Reconstruct rays from the same pixel scale and object-list offset as
    // the web. Don't divide by depth here: a divider can straddle the viewer.
    void flyThrough(const Primitive& d,Slice slice){
        auto ray=[&](Point p){
            return Vector{(p.x+(192+slice.x-width*.5f)*p.z)*2/(1.65f*width),
                          -(p.y+slice.y*p.z)/(160*1.65f),-p.z};
        };
        Vector a=ray(d.a),b=ray(d.b);
        float la=a.length(),lb=b.length();
        if(std::min(la,lb)<.001f)return;
        a=a*(1/la);b=b*(1/lb);
        Vector side{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
        float len=side.length();
        if(len<.00001f)return;
        side=side*((.0025f+.00065f*d.size)/len);
        // Fade the trailing end behind the viewer before the game retires
        // the web. An edge passing directly through the origin has no bearing.
        float facing=a.dot(b);
        float fade=std::clamp((1+facing)*40.f,0.f,1.f);
        auto colour=[&](Point p){
            auto c=palette()[p.cry];
            float k=fade*std::clamp(1+p.z/200.f,0.f,1.f)/200;
            return Vector{float(c>>16&255),float(c>>8&255),float(c&255)}*k;
        };
        auto ca=colour(d.a),cb=colour(d.b);
        if(!fade)return;
        float angle=std::atan2(len,facing);
        auto tangent=(b-a*facing)*(1/len);
        auto section=[&](float t,float sign){
            auto dir=t==0?a:t==1?b:a*std::cos(angle*t)+tangent*std::sin(angle*t);
            auto c=ca*(1-t)+cb*t;
            float radius=std::lerp(webDepth(d.a.z),webDepth(d.b.z),t)/std::max(.82f,-dir.z);
            auto v=(dir+side*sign)*radius;
            return Vertex{v.x,v.y,v.z,c.x,c.y,c.z,sign};
        };
        // Keep the stroke on the enclosure as it sweeps past the sides.
        int steps=std::max(1,int(std::ceil(angle*6)));
        for(int i=0;i<steps;i++){
            float s=float(i)/steps,t=float(i+1)/steps;
            quad(section(s,-1),section(s,1),section(t,1),section(t,-1));
        }
    }

    void warpFlash(uint16_t cry){
        int start=int(mesh.size());
        auto c=palette()[cry];
        // The original background register drives each colour change. Keep
        // its centre and roll the brightness off toward the sides and rear.
        auto point=[&](int i,int j){
            float angle=(i%48)*6.2831853f/48,theta=j*3.14159265f/32;
            float r=j==32?0:8*sinf(theta),f=cosf(theta);
            float u=std::clamp((f+.85f)/1.7f,0.f,1.f);
            float k=(.08f+.92f*u*u*(3-2*u))/255;
            return Vertex{r*cosf(angle),r*sinf(angle),-8*f,(c>>16&255)*k,(c>>8&255)*k,(c&255)*k};
        };
        for(int j=0;j<32;j++)for(int i=0;i<48;i++)
            quad(point(i,j),point(i+1,j),point(i+1,j+1),point(i,j+1));
        batches.push_back({start,int(mesh.size())-start,-1,1});
    }

    // A short luminous stroke oriented along the flight path. The same
    // world-space vertices serve both eyes, including side and rear views.
    void streak(float x,float y,float z,float size,float intensity,uint32_t rgb){
        float radius=std::hypot(x,y);
        if(radius<.01f || intensity<=0)return;
        float dx=x/radius*size,dy=y/radius*size;
        auto end=[&](float side,float tail){
            float scale=intensity*(1-.92f*tail)/255;
            return Vertex{x-side*dy-tail*dx,y+side*dx-tail*dy,z-tail*size*5,
                ((rgb>>16)&255)*scale,((rgb>>8)&255)*scale,(rgb&255)*scale,side};
        };
        quad(end(-1,0),end(1,0),end(1,1),end(-1,1));
    }
    void trail(Vector a,Vector b,float light,uint32_t rgb){
        // Tangent to the actual path, including the curve past the viewer.
        Vector cross{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
        float length=cross.length();
        if(length<.00001f || light<=0)return;
        auto side=cross*(.009f/length);
        auto vertex=[&](Vector p,float sign,float intensity){
            auto v=p+side*sign;
            float k=light*intensity/255;
            return Vertex{v.x,v.y,v.z,((rgb>>16)&255)*k,((rgb>>8)&255)*k,(rgb&255)*k,sign};
        };
        quad(vertex(a,-1,1),vertex(a,1,1),vertex(b,1,.04f),vertex(b,-1,.04f));
    }
    void lights(const Game& game){
        const auto& f=game.flights;
        float mix=gain/.36f;
        for(const auto& s:f.sparks){
            float t=float(s.age);
            auto a=s.position(t),b=s.position(std::max(0.f,t-1.45f));
            float fade=std::min({1.f,t/4,(s.life-t)/16,(std::min(a.length(),b.length())-.8f)*5});
            trail(a,b,mix*fade*.88f,s.rgb);
        }
        for(const auto& exposure:f.history){
            float age=float(f.clock-exposure.born)/Flights::lifetime;
            float fade=std::clamp(std::min(age*8,(1-age)*5),0.f,1.f);
            fade*=std::sqrt(300.f/std::max(300.f,float(exposure.lights.size())));
            for(auto light:exposure.lights){
                // Follow the real feedback motion, settling before the
                // near pass so its direction cannot flip through the centre.
                if(light.dx || light.dy){
                    float u=std::min(1.f,age*(light.depth+1.7f)/(light.depth-1.65f));
                    light.x+=u*(2-u)*light.dx;light.y+=u*(2-u)*light.dy;
                }
                float r=std::hypot(light.x,light.y);
                if(r<.015f)continue;
                float z=age*(light.depth+1.7f)-light.depth;
                // Flare out of the centre before reaching the wearer.
                float t=std::clamp((z+1.65f)/1.65f,0.f,1.f);
                float bend=1+t*t*(3-2*t)*std::max(0.f,.92f/r-1);
                float strength=.14f+.5f*std::clamp(z+2.f,0.f,1.f);
                streak(light.x*bend,light.y*bend,z,.015f,mix*fade*strength,light.rgb);
            }
        }
        // The original star cube wraps at 2048. Fade at both ends of
        // that wrap and around the viewer, never at the display edges.
        for(int i=0;i<2;i++)for(auto p:game.pages.stars[i]){
            float spacing=game.pages.spacing[i];
            for(int j=0;j<=(spacing?3:0);j++){
                float depth=p.z+j*spacing;
                depth-=2048*std::floor(depth/2048);
                float x=p.x*.00165f,y=p.y*.0018f,z=1.65f-.00375f*depth;
                float fade=std::clamp(std::min({depth/256,(2048-depth)/256,
                    (x*x+y*y+z*z-.56f)*1.5f}),0.f,1.f);
                auto cry=j?(p.cry&0xff00)|(255-int(depth/8)):p.cry;
                if(j)fade*=std::min(1.f,std::abs(spacing)/32);
                streak(x,y,z,.013f,mix*fade*.58f,palette()[cry]);
            }
        }
    }

    void environment(const Game& game){
        background=game.vlm.Picture();
        const auto& range=game.field.ranges;
        effect.clear();
        // Put the feedback picture beyond the playfield. Use a continuous
        // mirrored longitude at the seam and clamp the two polar caps.
        auto sky=[](int i,int j){
            float u=i/64.f,v=j/32.f,lon=(u-.5f)*6.2831853f,lat=(.5f-v)*3.14159265f;
            return Vertex{8*sinf(lon)*cosf(lat),8*sinf(lat),-8*cosf(lon)*cosf(lat),
                          u*2-.5f,.5f-lat*.5f,0};
        };
        for(int j=0;j<32;j++)for(int i=0;i<64;i++)
            quad(sky(i,j),sky(i+1,j),sky(i+1,j+1),sky(i,j+1));
        if(!game.flat && range.size()==background.size()){
            effect=background;
            // Carry each instrument's marks through the VLM's own feedback
            // history. Old echoes approach the outer panorama continuously.
            const auto& layers=game.field.layers;
            auto radiusAt=[&](int i){
                auto d=range[i];
                if(layers.empty())return d==vlm_space::model?6.6f:3.4f+2.9f*d/(160.f+d);
                auto l=layers[i];
                float near=d==vlm_space::model?5.2f-.36f*l.slot:3.1f+2.5f*d/(160.f+d);
                return 8.f-(8.f-near)/(1+.075f*l.age);
            };
            for(int y=0;y<238;y++)for(int x=0;x<skyWidth;){
                int first=x,at=y*skyWidth+x;
                uint16_t d=range[at];
                if(!d){x++;continue;}
                while(x<skyWidth && x-first<12 && range[y*skyWidth+x]==d){
                    if(!layers.empty() && (layers[at].slot!=layers[y*skyWidth+x].slot ||
                                            layers[at].age!=layers[y*skyWidth+x].age))break;
                    background[y*skyWidth+x]=0;
                    x++;
                }
                float radius=radiusAt(at);
                auto join=[&](int i){
                    if(d!=vlm_space::model || layers.empty() || range[i]!=d || layers[at].slot!=layers[i].slot)
                        return radius;
                    return .5f*(radius+radiusAt(i));
                };
                float left=first?join(at-1):radius,right=x<skyWidth?join(y*skyWidth+x):radius;
                stats[d==vlm_space::model?7:6]+=x-first;
                // Each half of the enclosure mirrors along one side meridian.
                for(int back=0;back<2;back++){
                    auto point=[&](int px,int py){
                        float u=float(px)/skyWidth,v=py/240.f;
                        float radius=px==first?left:right;
                        float lon=(u-.5f)*3.14159265f,lat=(.5f-v)*2;
                        return Vertex{radius*sinf(lon)*cosf(lat),radius*sinf(lat),
                            (back?radius:-radius)*cosf(lon)*cosf(lat),u,v,1};
                    };
                    quad(point(first,y),point(x,y),point(x,y+1),point(first,y+1));
                }
            }
        }
        skyEnd=int(mesh.size());
    }
    void append(const Primitive& d,Slice slice,int width){
        auto vertex=[&](Point p,float dx=0,float dy=0){
            float z=std::max(.92f,webDepth(p.z)-d.lift);
            auto c=palette()[p.cry];
            float gain=d.kind==Shape::Beam?1.f/200:1.f/255;
            if(d.kind==Shape::Star)gain*=std::max(0.f,1.f-this->gain/.35f);
            return Vertex{(p.x+dx+slice.x-width*.5f+.5f)*2.f/width*z/1.65f,
                          (120-p.y-dy-slice.y-.5f)*1.5f/240*z/1.65f,-z,
                          ((c>>16)&255)*gain,((c>>8)&255)*gain,(c&255)*gain};
        };
        if(d.kind==Shape::Star && gain>.35f)return;
        if(d.kind==Shape::Surface){
            auto corner=[&](float x,Point p){
                auto v=vertex(p,x-p.x-.5f,-.5f);
                v.r=x/384;v.g=(p.y+slice.page*280)/560;v.edge=2;
                return v;
            };
            quad(corner(0,d.a),corner(384,d.a),corner(384,d.b),corner(0,d.b));
        }else if(d.kind==Shape::Lane || d.kind==Shape::Model){
            mesh.insert(mesh.end(),{vertex(d.a),vertex(d.b),vertex(d.c)});
        }else if(d.kind==Shape::Beam){
            auto a=vertex(d.a),b=vertex(d.b);
            float dx=b.x/b.z-a.x/a.z,dy=b.y/b.z-a.y/a.z;
            float len=std::hypot(dx,dy);
            if(len<.00001f)return;
            auto side=[&](Vertex p,float sign){
                float width=.0025f+.00065f*d.size;
                p.x-=sign*width*p.z*dy/len;
                p.y+=sign*width*p.z*dx/len;
                p.edge=sign;
                return p;
            };
            quad(side(a,1),side(a,-1),side(b,-1),side(b,1));
        }else{
            float hi=d.size-.5f;
            quad(vertex(d.a,-.5f,-.5f),vertex(d.a,hi,-.5f),vertex(d.a,hi,hi),vertex(d.a,-.5f,hi));
        }
    }
};
}
