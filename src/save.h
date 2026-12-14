#pragma once
#include "cartridge_runtime.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <future>

namespace t25 {
// The cartridge may rewrite several words at once. Publish complete snapshots,
// with at most one writer, and settle the last generation on normal shutdown.
struct Save: tempest2000::CartridgeEeprom {
    using Image=std::array<uint16_t,64>;
    Image data{};
    std::filesystem::path file;
    std::future<bool> pending;
    bool dirty=false;
    explicit Save(bool persist){
        auto home=std::getenv("HOME"),dir=std::getenv("XDG_DATA_HOME");
        if(!persist || (!home && (!dir || !*dir)))return;
        file=(dir && *dir?std::filesystem::path(dir):std::filesystem::path(home)/".local/share")
            /"tempest2500"/"cartridge.eeprom";
        if(std::filesystem::exists(file)){
            std::ifstream f(file,std::ios::binary);
            if(!f.read(reinterpret_cast<char*>(data.data()),sizeof data) || f.peek()!=EOF)
                throw std::runtime_error("Invalid Tempest EEPROM size or read failure");
        }
    }
    uint16_t read(unsigned i) override{return data[i&63];}
    void write(unsigned i,uint16_t v) override{
        if(data[i&63]!=v){data[i&63]=v;dirty=true;}
    }
    static bool store(std::filesystem::path path,Image image){
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(),ec);
        if(ec)return false;
        auto temp=path;temp+=".tmp";
        std::ofstream f(temp,std::ios::binary|std::ios::trunc);
        f.write(reinterpret_cast<const char*>(image.data()),sizeof image);
        f.close();
        if(!f)return false;
        std::filesystem::rename(temp,path,ec);
        return !ec;
    }
    void flush(bool last=false){
        if(file.empty())return;
        if(pending.valid()){
            if(!last && pending.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
            if(!pending.get()){dirty=true;std::fputs("EEPROM write failed\n",stderr);}
        }
        if(!dirty)return;
        if(last){
            if(!store(file,data))std::fputs("Failed to save EEPROM\n",stderr);
        }else pending=std::async(std::launch::async,store,file,data);
        dirty=false;
    }
    ~Save(){flush(true);}
};
}
