#pragma once
#include "beam.h"
#include "save.h"
#include "vlm_space.h"
#include "cartridge_runtime.h"
#include "framebuffer_colour.h"
#include "vlm_layer.h"
#include "world_update.h"
#include "flight.h"
#include "steer.h"
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace t25 {
using namespace tempest2000;
inline std::vector<uint8_t> read(const std::filesystem::path& p){
    std::ifstream f(p,std::ios::binary);
    if(!f) throw std::runtime_error("Cannot open "+p.string());
    return {std::istreambuf_iterator<char>(f),{}};
}
struct Game: CartridgeOutput {
    Save save;
    std::vector<uint8_t> rom;
    vlm_engine::Engine vlm;
    vlm_space::Field field;
    float gain=0;
    bool visualizer=false;
    Pilot pilot;
    Ray hand{};
    Rail rail{};
    bool demoHand=false;
    std::unique_ptr<CartridgeRuntime> rt;
    std::vector<uint32_t> screen;
    std::vector<int16_t> sound,track;
    size_t cursor=0;
    int selectWave=0;
    Pages pages;
    Flights flights;
    bool flat=std::getenv("T25_FLAT")!=nullptr;
    JaguarPad pad{};
    int wave=-1,preset=0,width=0,ticks=0,combatTicks=0;
    bool combat=false,left=false,right=false;
    explicit Game(bool persist=false,bool music=false):save(persist && !music),visualizer(music){
        vlm_cart::Info info;
        std::string why;
        if(vlm_cart::Build(read("game/VirtualLightMachine.jag"),&info,&why).empty() ||
           !vlm.Start(info.core,0,1,&why))throw std::runtime_error(why);
        vlm.SetWide(64);
        field.history=!flat && !music;
        if(music)return;
        for(auto& file:std::filesystem::directory_iterator("game")){
            auto p=file.path();
            if(p.filename().string().find("Tempest")!=std::string::npos &&
               (p.extension()==".j64"||p.extension()==".jag")){rom=read(p);break;}
        }
        if(rom.size()!=2097152)throw std::runtime_error("Expected 2 MiB game/Tempest*.j64 or .jag");
        rt=std::make_unique<CartridgeRuntime>(rom,VideoRegion::Ntsc,save,*this);
        rt->set_claw_input(&pilot);
    }
    ~Game(){sink=nullptr;}
    void next(){
        auto& list=t2k_vlm::effects();
        preset=(preset+1)%list.size();
        auto e=list[preset];
        vlm.Select(e.bank,e.effect);
    }
    bool enhanced_graphics() const override{return false;}
    unsigned host_mix_rate() const override{return 44100;}
    unsigned display_rate() const override{return 60000;}
    void sample_input(GameMemory&,ControllerMatrix& p) override{p.pads[0]=pad;}
    void video(std::span<const uint16_t> s,ControllerMatrix&) override{display_picture(s);}
    void audio(StereoSample s) override{sound.push_back(s.left);sound.push_back(s.right);}
    void display_picture(std::span<const uint16_t> s) override{
        width=int(s.size()/240);
        screen.resize(s.size());
        const auto& lut=palette();
        for(size_t i=0;i<s.size();++i)screen[i]=lut[s[i]];
    }
    void tick(){
        sound.clear();

        if(!track.empty()){
            ++ticks;
            sound.resize(2*735);
            for(auto& sample:sound){
                sample=track[cursor++];
                if(cursor==track.size())cursor=0;
            }
            effect();
            return;
        }
        JaguarPad arrows;
        for(auto b:{JaguarButton::Left,JaguarButton::Right,JaguarButton::Up,JaguarButton::Down})
            arrows.press(b,true);
        pilot.update(rail,hand,(pad.buttons&arrows.buttons)!=0);
        pages.births.clear();
        auto scene=rt->session().scene;
        bool spatial=!flat && (scene==CartridgeScene::Playing || scene==CartridgeScene::Bonus);
        sink=spatial?&pages:nullptr;
        ++ticks;
        if(ticks%60==0)save.flush();
        while(rt->now()*60 < uint64_t(ticks)*26590906)rt->step_foreground();
        sink=nullptr;
        auto& m=rt->memory();
        combat=m.read_long(0xe326)==0x80c960;
        rail=combat && spatial?Rail::read(pages,m,width):Rail{};
        if(demoHand && (ticks==1320 || ticks==1540 || ticks==1570) && rail.count)
            std::cerr<<"[t25] aim tick "<<ticks<<" lanes "<<rail.count<<" loop "<<rail.loop
                     <<" target "<<pilot.selected<<" position "<<m.read_long(m.read_long(0xcb08)+16)/65536.f
                     <<" sparks "<<flights.sparks.size()<<std::endl;
        if(!spatial && (!pages.page[0].ink.empty() || !pages.page[1].ink.empty()))pages={};
        if(combat){
            ++combatTicks;
            int level=m.read_word(0x83ee);
            if(level!=wave){if(wave>=0)next();wave=level;}
        }
        effect();
    }
    void effect(){
        if(!sound.empty())vlm.Push(sound.data(),sound.size()/2);
        auto vertical=t2k_vlm::steers_vertically({vlm.Bank(),vlm.Effect()});
        vlm.SetPad((left?(vertical?vlm_pad::kUp:vlm_pad::kLeft):0)|
                   (right?(vertical?vlm_pad::kDown:vlm_pad::kRight):0));
        if(left||right)vlm.SetVlmMode();
        std::string why;
        // Keep all temporal feedback on the original canvas. The compositor
        // only lifts the dots and triangles that survive its final scanout.
        bool travel=!flat && !visualizer && webFlight(rt->memory().read_long(0xe326));
        gain=std::clamp(gain+((combat || visualizer || travel)?.06f:-.06f),0.f,1.f);
        vlm_space::Scope capture(!flat && gain>0?&field:nullptr,vlm.Machine().R32(0xf03f40),vlm.Width());
        if(!vlm.Frame(&why))throw std::runtime_error(why);
        if(!flat && !visualizer)flights.advance(vlm.Picture(),field,vlm.Width(),pages,width,
            combat,gain,rt->memory().read_word(0xe854)!=0,rail,travel);
    }
    void scripted(){
        if(ticks==1320 && combat && save.file.empty()){
            auto depart=std::getenv("T25_DEPART");
            if(depart && std::atoi(depart)==1)
                begin_web_departure(const_cast<GameMemory&>(rt->memory()),{});
        }
        double t=ticks/60.;
        pad={};
        if(rt && selectWave && rt->session().scene==CartridgeScene::LevelChoice &&
           rt->memory().read_word(0x83ee)<selectWave){
            pad.press(JaguarButton::Up,true);
            return;
        }
        pad.press(JaguarButton::B,std::fmod(t,1.5)<.1 || (t>30 && std::fmod(t,.4)<.2));
        left=t>30 && std::fmod(t,5.)<1.2;
        right=t>30 && std::fmod(t,5.)>2.5 && std::fmod(t,5.)<3.4;
        pad.press(JaguarButton::Left,left);pad.press(JaguarButton::Right,right);
        if(demoHand && rail.count){
            if(ticks>=1230)pad.press(JaguarButton::B,true);
            pad.press(JaguarButton::C,ticks==1509);
            Vector origin{.25f,-.24f,-.45f};
            int lane=ticks<1290?rail.count/2:2;
            if(ticks<1291 || ticks==1490)
                hand={origin,rail.middle(ticks==1490?rail.count-2:lane)-origin};
        }
    }
};
}
