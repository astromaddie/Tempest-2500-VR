#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>
#include <SDL.h>
namespace t25 {
using Clock=std::chrono::steady_clock;
inline double elapsed(Clock::time_point start){return std::chrono::duration<double>(Clock::now()-start).count();}

struct TickClock {
    double phase=1,skipped=0;
    int advance(double seconds,bool active){
        if(!active){phase=0;return 0;}
        phase+=std::max(seconds,0.)*60;
        // A suspended desktop or driver stall must not trigger an unbounded catch-up.
        if(phase>=7){skipped+=std::floor(phase)-6;phase=6+std::fmod(phase,1.);}
        int ticks=int(phase+1e-8);
        phase-=ticks;
        return ticks;
    }
};
struct Audio {
    SDL_AudioDeviceID id=0;
    bool primed=false;
    int starved=0,high=0;
    long long pairs=0;
    void open(){
        SDL_AudioSpec spec{};
        spec.freq=44100;spec.format=AUDIO_S16SYS;spec.channels=2;spec.samples=512;
        id=SDL_OpenAudioDevice(nullptr,0,&spec,nullptr,0);
        if(!id)throw std::runtime_error(SDL_GetError());
    }
    void suspend(){
        if(primed || SDL_GetQueuedAudioSize(id)){
            SDL_PauseAudioDevice(id,1);SDL_ClearQueuedAudio(id);primed=false;
        }
    }
    void push(const std::vector<int16_t>& pcm){
        if(pcm.empty())return;
        int queued=SDL_GetQueuedAudioSize(id)/4;
        if(primed && !queued){++starved;suspend();}
        if(SDL_QueueAudio(id,pcm.data(),Uint32(pcm.size()*2)))throw std::runtime_error(SDL_GetError());
        pairs+=pcm.size()/2;
        queued+=int(pcm.size()/2);
        high=std::max(high,queued);
        if(!primed && queued>=2205){SDL_PauseAudioDevice(id,0);primed=true;}
    }
    ~Audio(){if(id)SDL_CloseAudioDevice(id);}
};
struct Stats {
    std::vector<float> tick,work,gpuWait,interval;
    int missed=0,failed=0;
    double seconds=0;
    int64_t prev=0;
    void frame(int64_t now,int64_t period){
        if(prev && now>prev){
            auto delta=now-prev;
            seconds+=delta*1.e-9;
            interval.push_back(delta*1.e-6);
            if(period>0)missed+=std::max(0,int((delta+period/2)/period)-1);
        }
        prev=now;
    }
    static void report(const char* name,std::vector<float>& a){
        if(a.empty())return;
        std::sort(a.begin(),a.end());
        std::fprintf(stderr,"[t25] %s n=%zu ms p50=%.3f p95=%.3f max=%.3f\n",
            name,a.size(),a[a.size()/2],a[a.size()*95/100],a.back());
    }
    void finish(const Audio& audio,const TickClock& sim){
        report("tick",tick);report("frame-work",work);report("gpu-wait",gpuWait);report("predicted-delta",interval);
        std::fprintf(stderr,"[t25] active=%.3fs Hz=%.2f missed-periods=%d submission-failures=%d skipped-ticks=%.0f audio-pairs=%lld queue-empty=%d queue-max=%d\n",
            seconds,seconds>0?interval.size()/seconds:0,missed,failed,sim.skipped,audio.pairs,audio.starved,audio.high);
    }
};
}
