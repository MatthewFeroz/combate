#pragma once
#include "Studio.hpp"

namespace fl {
struct ExchangeFormat {
    static constexpr uint32_t version=11;
    static constexpr int maxBytes=16*1024*1024;
    static_assert(sizeof(Fight)==16200,"Review saved exchange fields and version when the simulation changes");

    static bool write(Exchange& take,std::vector<uint32_t>& data);
    static bool read(Exchange& take,std::vector<uint32_t>& data,const Rig* rigs,uint32_t revision=version);
    static uint32_t digest(const Fight& fight);
};
}
