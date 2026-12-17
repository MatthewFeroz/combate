#pragma once
#include "Fight.hpp"
#include <cstdio>

inline bool readMeasurements(const char* path, fl::Rig& rig) {
    auto* file=std::fopen(path,"rb");
    if(!file) return false;
    bool valid=std::fread(&rig,sizeof rig,1,file)==1&&std::fgetc(file)==EOF&&!std::ferror(file);
    std::fclose(file);
    return valid;
}
