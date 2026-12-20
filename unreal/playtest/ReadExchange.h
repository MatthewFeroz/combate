#pragma once
#include "ExchangeFormat.h"
#include <fstream>
#include <zlib.h>

inline bool readExchange(const char* path,const fl::Rig (&rigs)[2],fl::Exchange& take,std::vector<uint32_t>& raw) {
    using namespace fl;
    std::ifstream file(path,std::ios::binary|std::ios::ate);
    auto size=file.tellg();
    uint32_t header[5];
    if(size<=std::streamoff(sizeof header)||size>ExchangeFormat::maxBytes) return false;
    if(!file.seekg(0).read((char*)header,sizeof header)) return false;
    auto [tag,version,models,bytes,checksum]=header;
    if(tag!=0x43584243||version<1||version>ExchangeFormat::version||!bytes||bytes%4||bytes>ExchangeFormat::maxBytes||
       models!=crc32(0,(const Bytef*)rigs,sizeof rigs)) return false;
    std::vector<Bytef> compressed(size-std::streamoff(sizeof header));
    if(!file.read((char*)compressed.data(),compressed.size())) return false;
    raw.resize(bytes/4);
    uLongf length=bytes,consumed=compressed.size();
    if(uncompress2((Bytef*)raw.data(),&length,compressed.data(),&consumed)!=Z_OK||
       length!=bytes||consumed!=compressed.size()||crc32(0,(const Bytef*)raw.data(),bytes)!=checksum) return false;
    return ExchangeFormat::read(take,raw,rigs,version);
}
