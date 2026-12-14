#include "render.h"
#include "simulation.h"
#include <cstring>
#include "controls.h"
#ifdef __APPLE__
#include <OpenGL/OpenGL.h>
#endif
using namespace t25;

static int setting(const char* name,int fallback=0){
    auto p=std::getenv(name);
    return p?std::atoi(p):fallback;
}
static void desktop(Renderer& renderer,int width,int height,bool stereo){
    int n=stereo?2:1,w=width/n;
    float y=atanf(std::max(.55f,.72f*height/w)),x=atanf(tanf(y)*w/height);
    for(int i=0;i<n;i++){
        vr_view_t v={{{0,0,0,1},{stereo?(i?.032f:-.032f):0,0,0}},{-x,x,y,-y}};
        v.pose.position[0]+=setting("T25_SHIFT_MM")*.001f;
        renderer.eye(v,i*w,w,height);
    }
}

#ifdef FRAME_XR
struct Headset{
    vr_xr_t xr{};
    bool recenter=true;
    struct Readback {
        GLuint pbo=0;
        int w=0,h=0;
        void start(int width,int height){
            w=width;h=height;
            GLint pack,buffer;
            glGetIntegerv(GL_PACK_ALIGNMENT,&pack);
            glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING,&buffer);
            glGenBuffers(1,&pbo);
            glBindBuffer(GL_PIXEL_PACK_BUFFER,pbo);
            glBufferData(GL_PIXEL_PACK_BUFFER,w*h*3,nullptr,GL_STREAM_READ);
            glPixelStorei(GL_PACK_ALIGNMENT,1);
            glReadPixels(0,0,w,h,GL_RGB,GL_UNSIGNED_BYTE,nullptr);
            glPixelStorei(GL_PACK_ALIGNMENT,pack);
            glBindBuffer(GL_PIXEL_PACK_BUFFER,buffer);
        }
        void save(int i){
            if(!pbo)return;
            glBindBuffer(GL_PIXEL_PACK_BUFFER,pbo);
            auto p=static_cast<const char*>(glMapBuffer(GL_PIXEL_PACK_BUFFER,GL_READ_ONLY));
            if(!p)throw std::runtime_error("Eye readback failed");
            std::ofstream f(i?"right.ppm":"left.ppm",std::ios::binary);
            f<<"P6\n"<<w<<" "<<h<<"\n255\n";
            for(int y=h-1;y>=0;y--)f.write(p+y*w*3,w*3);
            glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
            glBindBuffer(GL_PIXEL_PACK_BUFFER,0);
            glDeleteBuffers(1,&pbo);
            if(!f || glGetError()!=GL_NO_ERROR)throw std::runtime_error("Eye capture failed");
        }
    } readback[2];
    void init(SDL_Window* window){
        vr_xr_api_t api{};vr_xr_api_loader(&api);
        vr_xr_config_t config{};
        config.app_name="Tempest 2500";config.resolution_scale=2160.f/VR_EYE_BASE_PX;config.fov_mode=3;
        if(!vr_gl_init(window)||!vr_xr_instance_create(&xr,&api,&config))
            throw std::runtime_error("OpenXR instance or GLX unavailable");
        int major,minor;vr_gl_version(&major,&minor);
        if(!vr_xr_session_create(&xr,vr_gl_graphics_binding()))
            throw std::runtime_error("OpenXR session failed");
        std::fprintf(stderr,"[t25] eyes %ux%u %ux%u controllers=%d\n",xr.eye[0].width,xr.eye[0].height,
                     xr.eye[1].width,xr.eye[1].height,SDL_NumJoysticks());
    }
    bool draw(Renderer& renderer,bool capture,Stats* stats){
        auto& frame=xr.frame;
        bool ready=frame.should_render && frame.views_valid;
        if(ready && recenter){
            vr_pose_t head;vr_head_pose(frame.views,&head);
            vr_recentre_from_head(&head,&renderer.anchor);recenter=false;
        }
        int acquired=0;
        for(int i=0;ready && i<2;i++){
            auto& sc=xr.eye[i];uint32_t idx;
            if(!vr_xr_swapchain_acquire(&xr,&sc,&idx)){ready=false;break;}
            ++acquired;
            glBindFramebuffer(GL_FRAMEBUFFER,renderer.fbo);
            glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,sc.images[idx].image,0);
            ready=glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
            if(ready)renderer.eye(frame.views[i],0,sc.width,sc.height);
            if(ready && capture)readback[i].start(sc.width,sc.height);
            glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,0,0);
            glBindFramebuffer(GL_FRAMEBUFFER,0);
        }
        if(acquired){
            auto before=Clock::now();
            // Both eyes are queued before waiting for this GL context. Frame
            // imports the images in another process on the Vulkan compositor.
            glFinish();
            if(stats)stats->gpuWait.push_back(elapsed(before)*1000);
            for(int i=0;i<acquired;i++)if(!vr_xr_swapchain_release(&xr,&xr.eye[i]))ready=false;
            if(glGetError()!=GL_NO_ERROR)ready=false;
        }
        XrCompositionLayerProjection layer{};
        XrCompositionLayerProjectionView views[2]{};
        if(ready)vr_xr_projection_layer(&xr,&layer,views);
        auto base=reinterpret_cast<const XrCompositionLayerBaseHeader*>(&layer);
        return vr_xr_frame_end(&xr,&base,ready?1:0) && ready;
    }
    ~Headset(){if(xr.instance){vr_xr_destroy(&xr);vr_gl_shutdown();}}
};
#endif

static void smoke(Game& g){
    int peak=0,active=0;
    int total=setting("T25_TICK",1320);
    for(int i=0;i<total;i++){
        g.scripted();g.tick();
        for(auto s:g.sound)peak=std::max(peak,std::abs(int(s)));
        if(g.combat && g.pages.count(Shape::Beam)>0)active++;
    }
    std::cerr<<"wave "<<g.wave<<" rows "<<g.pages.rows.size()<<" w "<<g.width;
    for(auto r:g.pages.rows)std::cerr<<" page "<<r.page<<" "<<r.x<<","<<r.y<<" "<<r.first<<".."<<r.end;
    for(int k=0;k<6;k++)std::cerr<<" "<<g.pages.count(Shape(k));
    Scene scene;
    scene.build(g);
    std::cerr<<" VLM particles "<<scene.stats[6]<<" model "<<scene.stats[7]<<std::endl;
    int lit=0;
    for(auto c:g.vlm.Picture())if(c&0xffffff)lit++;
    std::cout<<total<<" ticks: "<<active<<" combat ticks with geometry, "<<g.pages.count(Shape::Beam)<<" beams, audio peak "<<peak
             <<", VLM lit pixels "<<lit<<std::endl;
    if(!peak||!lit||(!g.visualizer && g.screen.empty())||(!g.visualizer && !std::getenv("T25_FLAT")&&total==1320 && (!active||!g.pages.count(Shape::Beam)||!g.pages.count(Shape::Lane)||!g.pages.count(Shape::Model))))throw std::runtime_error("Smoke test failed");
}
static void snapshot(int w,int h){
    std::vector<unsigned char> rgb(w*h*3);
    glReadPixels(0,0,w,h,GL_RGB,GL_UNSIGNED_BYTE,rgb.data());
    if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("GL readback failed");
    std::filesystem::create_directories("build");
    std::ofstream f("build/stereo.ppm",std::ios::binary);
    f<<"P6\n"<<w<<" "<<h<<"\n255\n";
    for(int y=h-1;y>=0;y--)f.write((char*)rgb.data()+3*w*y,3*w);
    if(!f)throw std::runtime_error("Cannot write stereo.ppm");
}
int main(int argc,char** argv)try{
    std::string mode=argc>1?argv[1]:"";
    int probe=setting("T25_PROBE"),dump=setting("T25_CAPTURE");
    const char* song=nullptr;
    for(int i=1;i<argc;i++)if(std::string(argv[i])=="--music"){
        if(++i>=argc)throw std::runtime_error("Expected --music song.wav");
        song=argv[i];
    }
    auto game=std::make_unique<Game>(!probe && mode!="--test" && mode!="--capture",song!=nullptr);
    auto& g=*game;
    if(song){
        SDL_AudioSpec spec{};Uint8* bytes=nullptr;Uint32 length=0;
        if(!SDL_LoadWAV(song,&spec,&bytes,&length))throw std::runtime_error(SDL_GetError());
        std::unique_ptr<Uint8,decltype(&SDL_FreeWAV)> wav(bytes,SDL_FreeWAV);
        if(!length || length%4 || spec.freq!=44100 || spec.format!=AUDIO_S16SYS || spec.channels!=2)
            throw std::runtime_error("Use a 44.1 kHz 16-bit stereo WAV");
        g.track.resize(length/2);
        std::memcpy(g.track.data(),bytes,length);
    }
    if(mode=="--capture" || mode=="--test" || probe)g.selectWave=std::clamp(setting("T25_WAVE"),0,14)&~1;
    for(int i=0;i<setting("T25_PRESET");i++)g.next();
    g.demoHand=(probe || mode=="--capture" || mode=="--test") && setting("T25_HAND");
    if(probe){
        for(int i=0;i<1260;i++){g.scripted();g.tick();}
    }
    bool capture=mode=="--capture",stereo=mode=="--stereo"||capture;
    if(capture||mode=="--test"){smoke(g);if(!capture)return 0;}
    bool vr=mode=="--xr";
#ifndef FRAME_XR
    if(vr)throw std::runtime_error("Use the Linux build for XR");
#endif
#ifdef __APPLE__
    if(capture){
        CGLPixelFormatAttribute attrs[]={kCGLPFAOpenGLProfile,CGLPixelFormatAttribute(kCGLOGLPVersion_3_2_Core),kCGLPFAAllowOfflineRenderers,CGLPixelFormatAttribute(0)};
        CGLPixelFormatObj pixel;GLint count;CGLContextObj ctx;
        if(CGLChoosePixelFormat(attrs,&pixel,&count)||!count||CGLCreateContext(pixel,nullptr,&ctx)||CGLSetCurrentContext(ctx))
            throw std::runtime_error("Offscreen CGL unavailable");
        CGLReleasePixelFormat(pixel);
        Renderer r;
        GLuint target;glGenRenderbuffers(1,&target);glBindRenderbuffer(GL_RENDERBUFFER,target);
        glRenderbufferStorage(GL_RENDERBUFFER,GL_RGBA8,1280,640);
        glBindFramebuffer(GL_FRAMEBUFFER,r.fbo);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_RENDERBUFFER,target);
        if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)throw std::runtime_error("Capture framebuffer incomplete");
        r.upload(g);desktop(r,1280,640,true);snapshot(1280,640);
        CGLSetCurrentContext(nullptr);CGLReleaseContext(ctx);return 0;
    }
#endif
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMECONTROLLER|(capture?0:SDL_INIT_AUDIO)))throw std::runtime_error(SDL_GetError());
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS,SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
    auto win=SDL_CreateWindow("Tempest 2500",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,
        vr?64:1280,vr?64:640,SDL_WINDOW_OPENGL|SDL_WINDOW_RESIZABLE|((vr||capture)?SDL_WINDOW_HIDDEN:0));
    if(!win||!SDL_GL_CreateContext(win))throw std::runtime_error(SDL_GetError());
#ifndef __APPLE__
    glewExperimental=GL_TRUE;if(glewInit()!=GLEW_OK)throw std::runtime_error("GLEW");
    glGetError();
#endif
    SDL_GL_SetSwapInterval(vr?0:1);
#ifdef FRAME_XR
    Headset headset;
    if(vr)headset.init(win);
#endif
    Renderer renderer;
    if(capture){
        renderer.upload(g);desktop(renderer,1280,640,true);snapshot(1280,640);return 0;
    }
    Audio audio;
    audio.open();
    Stats stats;
    TickClock sim;
    SDL_GameController* controller=nullptr;
    Controls controls;
#ifdef FRAME_XR
    if(vr){
        controls.init(headset.xr);
        std::fprintf(stderr,"[t25] input attached=%d\n",int(controls.attached));
    }
#endif
    Simulation simulation(g,audio,probe?&stats:nullptr);
    Scene scene;
    auto clock=Clock::now();
    bool running=true,changePreset=false;
    int64_t previous=0;
    while(running){
        SDL_Event event;
        while(SDL_PollEvent(&event)){
            if(event.type==SDL_QUIT)running=false;
            if(event.type==SDL_CONTROLLERDEVICEADDED&&!controller)controller=SDL_GameControllerOpen(event.cdevice.which);
            if(event.type==SDL_CONTROLLERDEVICEREMOVED&&controller&&!SDL_GameControllerGetAttached(controller)){
                SDL_GameControllerClose(controller);controller=nullptr;
            }
            if(event.type==SDL_CONTROLLERBUTTONDOWN && event.cbutton.button==SDL_CONTROLLER_BUTTON_Y)changePreset=true;
#ifdef FRAME_XR
            if(event.type==SDL_CONTROLLERBUTTONDOWN && event.cbutton.button==SDL_CONTROLLER_BUTTON_BACK)
                headset.recenter=true;
#endif
            if(event.type==SDL_KEYDOWN&&!event.key.repeat){
                if(event.key.keysym.sym==SDLK_ESCAPE)running=false;
                if(event.key.keysym.sym==SDLK_y)changePreset=true;
                if(event.key.keysym.sym==SDLK_v)stereo=!stereo;
#ifdef FRAME_XR
                if(event.key.keysym.sym==SDLK_r)headset.recenter=true;
#endif
            }
        }
#ifdef FRAME_XR
        if(vr){
            vr_xr_poll_events(&headset.xr);
            if(headset.xr.exit_requested||!running)break;
            if(!vr_xr_frame_begin(&headset.xr)){
                simulation.step(false,0,{},scene);stats.prev=previous=0;SDL_Delay(5);continue;
            }
        }
#endif
        auto now=Clock::now();
        double dt=std::chrono::duration<double>(now-clock).count();
        clock=now;
        bool active=true;
#ifdef FRAME_XR
        if(vr){
            auto& xr=headset.xr;
            active=vr_xr_sim_active(&xr);
            dt=previous?(xr.frame.predicted_display_time-previous)*1.e-9:0;
            previous=active?xr.frame.predicted_display_time:0;
            controls.poll(xr,active,renderer.anchor);
            if(controls.changed[Controls::Center])headset.recenter=true;
            if(controls.changed[Controls::Effect])changePreset=true;
            if(probe && active){
                stats.frame(xr.frame.predicted_display_time,xr.frame.predicted_display_period);
            }else stats.prev=0;
        }
#endif
        if(!active)changePreset=false;
        int due=sim.advance(dt,active);
        auto keys=SDL_GetKeyboardState(nullptr);
        auto button=[&](SDL_GameControllerButton b){return controller&&SDL_GameControllerGetButton(controller,b);};
        int axis=controller?SDL_GameControllerGetAxis(controller,SDL_CONTROLLER_AXIS_LEFTX):0;
        Input input;
        input.next=changePreset;
#ifdef FRAME_XR
        if(vr && active && !headset.recenter)input.hand=controls.ray;
        input.resetAim=vr && !g.demoHand && (headset.recenter || !controls.ray.valid());
#endif
        input.left=controls.x<-.4f||keys[SDL_SCANCODE_LEFT]||button(SDL_CONTROLLER_BUTTON_DPAD_LEFT)||axis<-13000;
        input.right=controls.x>.4f||keys[SDL_SCANCODE_RIGHT]||button(SDL_CONTROLLER_BUTTON_DPAD_RIGHT)||axis>13000;
        input.pad.press(JaguarButton::Left,input.left);input.pad.press(JaguarButton::Right,input.right);
        input.pad.press(JaguarButton::Up,controls.y>.4f||keys[SDL_SCANCODE_UP]||button(SDL_CONTROLLER_BUTTON_DPAD_UP));
        input.pad.press(JaguarButton::Down,controls.y<-.4f||keys[SDL_SCANCODE_DOWN]||button(SDL_CONTROLLER_BUTTON_DPAD_DOWN));
        input.pad.press(JaguarButton::B,controls.pressed[Controls::Fire]||keys[SDL_SCANCODE_SPACE]||keys[SDL_SCANCODE_RETURN]||button(SDL_CONTROLLER_BUTTON_A));
        input.pad.press(JaguarButton::A,controls.pressed[Controls::Jump]||keys[SDL_SCANCODE_Z]||button(SDL_CONTROLLER_BUTTON_X));
        input.pad.press(JaguarButton::C,controls.pressed[Controls::Zap]||keys[SDL_SCANCODE_X]||button(SDL_CONTROLLER_BUTTON_B));
        input.pad.press(JaguarButton::Pause,controls.pressed[Controls::Pause]||keys[SDL_SCANCODE_P]||button(SDL_CONTROLLER_BUTTON_START));
        if(simulation.step(active,due,input,scene))renderer.upload(scene);
        if(due)changePreset=false;
#ifdef FRAME_XR
        if(vr){
            renderer.hand=g.demoHand?scene.testHand:input.hand;
            bool capture=probe && active && dump>0 && scene.tick>=dump;
            bool ok=headset.draw(renderer,capture,probe && active?&stats:nullptr);
            if(capture){
                std::cerr<<"[t25] captured tick "<<scene.tick<<" wave "<<scene.wave<<" shapes";
                for(auto n:scene.stats)std::cerr<<" "<<n;
                std::cerr<<std::endl;
                dump=0;
            }
            if(probe && active){
                stats.work.push_back(elapsed(now)*1000);
                if(!ok)++stats.failed;
                if(stats.seconds>=probe)break;
            }
            continue;
        }
#endif
        int w,h;SDL_GL_GetDrawableSize(win,&w,&h);
        if(w>1&&h>0&&renderer.valid){desktop(renderer,w,h,stereo);SDL_GL_SwapWindow(win);}
        else SDL_Delay(5);
    }
    simulation.finish();
    if(simulation.error)std::rethrow_exception(simulation.error);
    if(probe)std::cerr<<"[t25] backlog "<<simulation.backlog<<" last tick "<<scene.tick<<std::endl;
    if(controller)SDL_GameControllerClose(controller);
    audio.suspend();
    if(probe){
        stats.finish(audio,sim);
#ifdef FRAME_XR
        for(int i=0;i<2;i++)headset.readback[i].save(i);
#endif
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
