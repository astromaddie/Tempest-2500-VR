#pragma once
#include "scene.h"
#include "timing.h"
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

namespace t25 {
struct Input {
    JaguarPad pad{};
    Ray hand{};
    bool left=false,right=false,next=false,resetAim=false;
};
struct Simulation {
    Game& game;
    Audio& audio;
    Stats* stats;
    std::mutex mutex;
    std::condition_variable ready;
    std::deque<Input> jobs;
    Scene pending;
    std::exception_ptr error;
    bool fresh=false,stop=false,active=true;
    int backlog=0;
    bool resetAim=false;
    std::thread worker;
    Simulation(Game& g,Audio& a,Stats* s):game(g),audio(a),stats(s),worker([this]{run();}){}
    void run()try{
        Scene building;
        std::unique_lock lock(mutex);
        for(;;){
            ready.wait(lock,[&]{return stop || !jobs.empty();});
            if(jobs.empty())return;
            Input input=jobs.front();
            jobs.pop_front();
            lock.unlock();
            auto start=Clock::now();
            game.pad=input.pad;game.left=input.left;game.right=input.right;
            if(input.next)game.next();
            if(input.resetAim)game.pilot={};
            if(!game.demoHand)game.hand=input.hand;
            if(stats)game.scripted();
            game.tick();
            if(stats)stats->tick.push_back(elapsed(start)*1000);
            lock.lock();
            if(active)audio.push(game.sound);
            if(!jobs.empty() || (game.screen.empty() && !game.visualizer))continue;
            lock.unlock();
            building.build(game);
            lock.lock();
            std::swap(pending,building);
            fresh=true;
        }
    }catch(...){
        std::lock_guard lock(mutex);
        error=std::current_exception();
    }
    bool step(bool focus,int count,Input input,Scene& scene){
        std::lock_guard lock(mutex);
        if(error)std::rethrow_exception(error);
        if(!focus && active){jobs.clear();audio.suspend();}
        active=focus;
        resetAim|=!focus || input.resetAim;
        if(active && count){
            for(int i=0;i<count;i++){
                input.resetAim=resetAim;resetAim=false;
                jobs.push_back(input);
                input.next=false;
            }
            backlog=std::max(backlog,int(jobs.size()));
            ready.notify_one();
        }
        if(!fresh)return false;
        std::swap(scene,pending);
        fresh=false;
        return true;
    }
    void finish(){
        if(!worker.joinable())return;
        {
            std::lock_guard lock(mutex);
            stop=true;
            ready.notify_one();
        }
        worker.join();
    }
    ~Simulation(){finish();}
};
}
