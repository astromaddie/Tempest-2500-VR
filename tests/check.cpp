#include "scene.h"
#include "timing.h"
#include "bonus_course.h"
extern "C" {
#include "xr/vr_math.h"
}
using namespace t25;
static void check(bool pass,const char* what){
    if(!pass)throw std::runtime_error(what);
}

static void clocks(){
    for(int hz:{60,72,90,120}){
        TickClock sim;
        int ticks=sim.advance(0,true);
        for(int i=1;i<=60*hz;i++){
            double delta=(int64_t(i)*1000000000/hz-int64_t(i-1)*1000000000/hz)*1e-9;
            ticks+=sim.advance(delta,true);
        }
        check(ticks==3601 && sim.skipped==0,"fixed rate");
        check(!sim.advance(10,false) && sim.advance(1./60,true)==1,"focus pause and resume");
    }
    vr_view_t eyes[2]{};
    for(int i=0;i<2;i++){
        vr_quat_from_yaw(.4f,eyes[i].pose.orientation);
        eyes[i].pose.position[0]=.125f+(i?.032f:-.032f);
        eyes[i].pose.position[1]=1.42f;
        eyes[i].pose.position[2]=-.062f;
    }
    vr_pose_t head{};
    vr_recentre_t center{};
    vr_head_pose(eyes,&head);
    vr_recentre_from_head(&head,&center);
    check(std::abs(center.yaw-.4f)<1.e-5f && std::abs(center.origin[0]-.125f)<1.e-5f &&
          std::abs(center.origin[1]-1.42f)<1.e-5f && std::abs(center.origin[2]+.062f)<1.e-5f,"yaw recenter");
    // At the source camera the near and far ends project onto their
    // original pixels. A sideways move separates them in inverse depth.
    Scene projection;
    projection.append({Shape::Lane,{88,77,120,0},{88,77,760,0},{32,50,120,0}},
                      {1,-8,9,9,240},356);
    const auto near=projection.mesh.at(0),far=projection.mesh.at(1);
    auto x=[](Vertex a,float eye){return (a.x-eye)/-a.z;};
    check(std::abs(x(near,0)-x(far,0))<1.e-6f &&
          std::abs(near.y/near.z-far.y/far.z)<1.e-6f,"source camera projection");
    check(x(near,.095f)<x(far,.095f) && x(near,-.095f)>x(far,-.095f),"lateral parallax");
    Pages pages;
    pages.clear(0x100000);
    sink=&pages;
    stamp(0x100000,12,3,120,123,1,Shape::Sprite);
    pages.pending[0].push_back({{12,3,120,123},0,0});
    pages.begin();
    for(int i=0;i<28;i++)pages.scan(0x100000+i*768+8,10+i,0);
    check(pages.count(Shape::Sprite)==1 && pages.rows.size()==1,"partial page");
    check(pages.rows[0].x==-4 && pages.rows[0].y==10,"partial page offset");
    check(pages.births.size()==1,"missing burst on first scan");
    pages.births.clear();pages.begin();pages.scan(0x100000,0,0);
    check(pages.births.empty(),"repeat scan duplicated burst");
    pages.clear(0x100000);
    check(pages.count(Shape::Sprite)==1,"immutable displayed page");
    pages.begin();pages.scan(0x100000,0,0);
    check(pages.rows.empty() && pages.count(Shape::Sprite)==0,"cleared page");
    sink=nullptr;
}

static void reach(const Rail& r){
    Vector hub{};
    for(int i=0;i<r.count;i++)hub=hub+r.middle(i)*(1.f/r.count);
    Vector hand{.25f,-.24f,-.45f};
    auto point=[&](Vector p){return Ray{hand,p-hand};};
    for(int i=0;i<r.count;i++){
        Vector v=r.middle(i)-hub;
        // Wave zero wraps. Wave two is horizontal, below the forward axis.
        Vector offset=r.loop?v*(.60f/v.length()):Vector{0,.60f,0};
        check(r.nearest(point(r.middle(i)+offset))==i,"wide rim acquisition");
        check(r.nearest(point(r.middle(i)-offset*.55f))==i,"inside rim");
        check(r.nearest(point(r.middle(i)+offset*1.5f),i)==i,"wide hold");
        check(r.nearest(point(r.middle(i)+offset*4.f),(i+1)%r.count)==i,"steer beyond rim");
    }
    if(r.loop){
        check(r.nearest(point(hub),2)==2,"hold across centre");
        check(r.nearest(point(hub))==-1,"ambiguous centre");
    }
    auto lane=r.middle(2);
    auto ray=point(lane);
    Pilot p;
    p.update(r,point(lane+Vector{.018f,0,0}),true);
    p.update(r,ray,false);
    check(p.selected==2,"immediate small sweep after stick");
    for(int i=0;i<30;i++){
        p.update(r,point(lane+Vector{(i&1)?.003f:-.003f,0,0}),false);
        check(p.selected==2,"steady pointer");
    }
    check(r.nearest(point({-4,-4,-1.65f}))<0,"idle off screen");
    p.update(r,point({-4,-4,-1.65f}),false);
    check(p.selected>=0 && (r.loop || p.selected==0),"far left overshoot");
    p.update(r,point({4,3,-1.65f}),false);
    check(p.selected>=0 && (r.loop || p.selected==r.count-1),"far right overshoot");
    HandSamples samples;
    check(samples.sample(ray,100000000).valid(),"real pose");
    check(samples.sample({},149000000).valid(),"short tracking gap");
    check(!samples.sample({},166000000).valid(),"sustained tracking loss");
    check(samples.sample(ray,175000000).valid(),"recovered pose");
    check(!samples.sample({hand,{0,0,1}},181000000).valid(),"deliberate turn away");
    check(!samples.sample({},184000000).valid(),"no stale ray");
}

static void aim(Game& game,int wave){
    check(Pilot::speed(15.5f,0,16,true,1)>0 && Pilot::speed(.5f,15,16,true,1)<0,"seam");
    check(Pilot::speed(.5f,10,11,false,1)>0 && Pilot::speed(10.5f,0,11,false,1)<0,"open ends");
    check(Pilot::speed(3.5f,3,16,true,1)==0,"lane centre");
    game.selectWave=wave;
    game.demoHand=true;
    auto& m=game.rt->memory();
    int first=0,second=0;
    int shells=0,front=0,back=0,past=0;
    Scene scene;
    for(int i=1;i<=1590;i++){
        game.scripted();game.tick();
        if(i>=1291 && i<1520 && game.rail.count){
            float pos=m.read_long(m.read_long(0xcb08)+16)/65536.f;
            if(i<1491 && !first && std::abs(pos-2.5f)<.01f)first=i-1290;
            if(i>=1491 && !second && std::abs(pos-(game.rail.count-1.5f))<.01f)second=i-1490;
        }
        if(i==1320)reach(game.rail);
        if(i==1491){
            scene.build(game);
            int target=game.rail.count-2;
            check((scene.light.centre()-game.rail.middle(target)).length()<.0001f,"beam leads claw");
            check((scene.light.centre()-scene.ship).length()>.08f,"destination distinct in transit");
            check(scene.light.backLeft.z<scene.light.left.z && scene.light.backRight.z<scene.light.right.z,
                  "lane highlight follows both dividers");
        }
        if((i>=1320 && i<1490) || i==1540){
            auto& rail=game.rail;
            int target=i==1540?rail.count-2:2;
            check(rail.count==(wave?11:16) && rail.loop==!wave,"rim");
            float x=m.read_long(m.read_long(0xcb08)+16)/65536.f;
            check(game.pilot.selected==target && std::abs(x-target-.5f)<.01f,"hold through pan");
            if(i==1540){
                scene.build(game);
                check(scene.ship.z<0 && scene.testHand.valid(),"laser endpoint");
            }
        }
        shells+=game.pages.births.size();
        for(auto& list:game.pages.shown)for(auto& d:list){
            if(d.kind==Shape::Sprite)check(!d.lift,"displaced shot");
            if(d.kind!=Shape::Particle)continue;
            front+=d.lift>.25f;back+=d.lift<-.1f;
        }
        for(auto& s:game.flights.sparks)past+=s.position(s.age).z>0;
    }
    std::cout<<"steering ticks "<<first<<" then "<<second<<std::endl;
    check(first>0 && first<=5 && second>0 && second<=(wave?10:5),"steering latency");
    std::cout<<"aim wave "<<wave<<" shells "<<shells<<" lifted "<<front<<" recessed "<<back
             <<" past "<<past<<std::endl;
    if(!wave)check(shells && front && back && past,"missing explosion volume");
    auto r=game.rail;
    check(r.count>0,"lost rail");
    game.pilot.update(r,game.hand,true);
    check(game.pilot.selected<0,"stick takeover");
    for(int i=0;i<20;i++)game.pilot.update(r,game.hand,false);
    check(game.pilot.selected<0,"stationary pointer took over");
    game.pilot.update(r,{{},r.middle(5)},false);
    check(game.pilot.selected==5,"pointer reacquisition");
    game.pilot.update(r,{},false);
    check(game.pilot.selected<0,"lost tracking");
    Flights f;
    f.sweep(r);check(f.sparks.empty(),"sweep at startup");
    r.wave++;f.sweep(r);f.sweep(r);
    check(int(f.sparks.size())==12*r.count,"wave transition");
}
static void transition(Game& game,int wave){
    check(wave>=0 && wave<=14 && wave%2==0,"expected an even wave from 0 to 14");
    game.selectWave=wave;
    Scene scene;
    int flightTicks=0,flashTicks=0,sideTicks=0,rearTicks=0;
    bool outgoing=false,incoming=false,hyperspace=false,arrival=false;
    for(int tick=1;tick<=2060;tick++){
        game.scripted();game.tick();
        auto mode=game.rt->memory().read_long(0xe326);
        if(tick==1320)check(game.combat && game.wave==wave && !game.pages.count(Shape::Web),"combat before departure");
        // Selecting later waves takes longer in the carousel.
        if(!wave ? tick==1000 : tick<1320 && mode==0x80c7ee && !arrival){
            scene.build(game);
            arrival=scene.skyEnd && game.pages.count(Shape::Web)>0;
        }
        if(tick<=1320 || !webFlight(mode))continue;
        ++flightTicks;
        scene.build(game);
        check(scene.skyEnd && scene.gain>.35f && scene.hud>scene.flight,"surround dropped in flight");
        hyperspace|=mode==0x80d4d4;
        for(auto slice:game.pages.rows){
            outgoing|=game.pages.spacing[slice.page]>0;
            incoming|=game.pages.spacing[slice.page]<0;
        }
        if(game.pages.flash){
            ++flashTicks;
            check(!game.screen.front(),"flash duplicated on HUD");
            const auto& batch=scene.batches.at(0);
            auto front=scene.mesh.at(batch.first),back=scene.mesh.at(batch.first+batch.count-2);
            check(batch.top<0 && front.z<0 && back.z>0 && front.r>back.r && back.r>0,"flash falloff");
        }
        if(mode!=0x80d474)continue;
        bool side=false,rear=false;
        for(auto batch:scene.batches)if(batch.top<0){
            for(int i=batch.first;i<batch.first+batch.count;i++){
                auto v=scene.mesh.at(i);
                float radius=std::sqrt(v.x*v.x+v.y*v.y+v.z*v.z);
                check(radius>1.3f && radius<4.f,"web too close or invalid");
                if(std::max({v.r,v.g,v.b})<.1f)continue;
                side|=std::abs(v.x)>std::abs(v.z);
                rear|=v.z>.5f;
            }
        }
        sideTicks+=side;rearTicks+=rear;
    }
    std::cout<<"flight ticks "<<flightTicks<<" side "<<sideTicks<<" rear "<<rearTicks<<" flash "<<flashTicks<<std::endl;
    check(arrival && outgoing && incoming && hyperspace,"missing flight phase");
    check(flashTicks && sideTicks>30 && rearTicks>30,"missing surround web or flash");
    check(game.combat && game.wave==wave+1 && !game.pages.count(Shape::Web),"return to combat");
}
static void effects(Game& game){
    game.visualizer=true;
    int particles=0,model=0,maxPoints=0;
    int i=0;
    for(auto e:t2k_vlm::effects()){
        game.vlm.Select(e.bank,e.effect);
        int dots=0,tri=0;
        for(int t=0;t<36;t++){
            game.scripted();
            game.tick();
            for(auto d:game.field.ranges)if(d){
                if(d==vlm_space::model)++tri;
                else ++dots;
            }
        }
        if(dots)particles++;
        if(tri)model++;
        if(dots || tri)std::cout<<"preset "<<i<<" effect "<<e.bank+1<<"-"<<e.effect<<" dots "<<dots<<" graphic "<<tri<<std::endl;
        ++i;
        maxPoints=std::max(maxPoints,dots);
    }
    std::cout<<i<<" presets, "<<particles<<" with projected particles and "<<model<<" with 2D geometry"<<std::endl;
    check(maxPoints>0 && model>0,"VLM ranges");
}
static void flight(const Game& game){
    Scene s;
    s.build(game);
    if(game.flat){
        check(s.flight==s.hud,"flat mode added spatial effects");
        return;
    }
    int behindWeb=0,between=0,past=0,peripheral=0;
    float nearest=10;
    for(int i=s.flight;i<s.hud;i+=6){
        const auto& a=s.mesh.at(i);
        const auto& b=s.mesh.at(i+1);
        float x=.5f*(a.x+b.x),y=.5f*(a.y+b.y);
        float distance=std::sqrt(x*x+y*y+a.z*a.z);
        check(std::isfinite(distance),"invalid effect coordinate");
        nearest=std::min(nearest,distance);
        if(a.z<-2.8f)behindWeb++;
        if(a.z>-1.32f && a.z<0)between++;
        if(a.z>0)past++;
        if(std::abs(x)>std::abs(a.z))peripheral++;
    }
    const auto stars=game.pages.stars[0].size()+game.pages.stars[1].size();
    std::cerr<<"flight stars "<<stars<<" behind web "<<behindWeb<<" near "<<between
             <<" past "<<past<<" sides "<<peripheral<<" closest "<<nearest<<std::endl;
    check(stars>0 && behindWeb && between && past && peripheral && nearest>.74f,
        "missing surround effects or close pass");
    check((s.hud-s.flight)/6>int(stars),"no VLM history");
}
int main(int argc,char** argv)try{
    clocks();
    if(argc>1 && std::string(argv[1])=="save"){
        // CTest supplies an isolated save directory.
        if(!std::getenv("T25_TEST_DATA"))throw std::runtime_error("Set T25_TEST_DATA to a disposable directory");
        if(setenv("XDG_DATA_HOME",std::getenv("T25_TEST_DATA"),1))return 1;
        {Save first(true);first.write(18,0xabcd);first.flush();first.write(25,0xeffe);}
        Save restart(true);
        check(restart.read(18)==0xabcd && restart.read(25)==0xeffe,"save round trip");
        return 0;
    }
    auto owner=std::make_unique<Game>();
    Game& game=*owner;
    if((argc==2 || argc==3) && std::string(argv[1])=="transition"){
        transition(game,argc==3?std::stoi(argv[2]):0);
        return 0;
    }
    if(argc==3 && std::string(argv[1])=="aim"){aim(game,std::atoi(argv[2]));return 0;}
    if(argc>1 && std::string(argv[1])=="effects"){effects(game);return 0;}
    auto& m=game.rt->memory();
    int seconds=argc>1?std::atoi(argv[1]):36,target=argc>2?std::atoi(argv[2]):0;
    int last=-1;
    if(argc==3)game.selectWave=target;
    int counters[7]{};
    uint64_t audio=0,samples=0;
    int paused=0,lastMode=-1;
    bool frozen=false,resumed=false;
    for(int tick=0;tick<seconds*60;tick++){
        // Exercise the production course entry on a disposable cartridge
        // after normal startup, without waiting for a full campaign.
        if(argc>3 && std::string(argv[3])=="bonus" && tick==1320){
            auto& ram=const_cast<GameMemory&>(m);
            auto& session=const_cast<CartridgeSession&>(game.rt->session());
            ram.write_word(0xaa2a,uint16_t(target));
            session.bonus=start_bonus_course(ram);
            session.scene=CartridgeScene::Bonus;
        }
        game.scripted();
        auto scene=game.rt->session().scene;
        if(argc>3 && std::string(argv[3])=="pause" && (tick==1510 || tick==1560))paused=8;
        if(paused>0){game.pad.press(JaguarButton::Pause,true);paused--;}
        game.tick();
        if(tick==1319 && argc==2)flight(game);
        for(auto s:game.sound)audio=audio*1099511628211ull+uint16_t(s);
        samples+=game.sound.size()/2;
        if(tick==1340 && argc>3 && std::string(argv[3])=="bonus")std::fill_n(counters,7,0);
        for(int k=0;k<7;k++)counters[k]=std::max(counters[k],game.pages.count(Shape(k)));
        if(m.read_word(0xe854))frozen=true;
        else if(frozen)resumed=true;
        const int mode=m.read_long(0xe326);
        if(int(scene)!=last || mode!=lastMode || tick%300==0){
            std::cout<<tick<<" scene "<<int(scene)<<" mode "<<std::hex<<mode<<std::dec<<" paused "<<m.read_word(0xe854)
                <<" wave "<<m.read_word(0x83ee)<<" beams "<<game.pages.count(Shape::Beam)<<" lanes "<<game.pages.count(Shape::Lane)<<std::endl;
            last=int(scene);lastMode=mode;
        }
    }
    std::cout<<"max counts";
    for(int c:counters)std::cout<<" "<<c;
    std::cout<<" samples "<<samples<<" hash "<<std::hex<<audio<<std::dec<<" cycles "<<game.rt->now()<<std::endl;
    if(argc==3)check(game.wave==target,"wave selection");
    if(argc>3 && std::string(argv[3])=="pause")check(frozen && resumed,"pause and resume");
    check(samples && audio && game.combatTicks,"missing combat or audio");
    if(argc>3 && std::string(argv[3])=="bonus"){
        check(counters[4] || counters[2],"bonus capture");
        if(target==0 || target==32)check(counters[6]>0,"ground or feedback missing");
        if(target==32)check(counters[4]<20000 && !counters[1],"stale feedback");
    }
    else if(!game.flat)check(counters[0] && counters[1] && counters[2],"missing shapes");
    return 0;
}catch(std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
