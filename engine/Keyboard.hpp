#pragma once
#include "Fight.hpp"
#include <bit>

namespace fl {
enum KeyboardLayout { Single, SharedLeft, SharedRight };
constexpr const char *keyboardNames[][11]={
    {"A","D","W","S","Space","L Shift","U","I","J","K","Y"},
    {"A","D","W","S","Space","L Shift","F","G","V","B","R"},
    {"Left","Right","Up","Down","L","R Shift","J","K","N","M","U"}
};
constexpr const char *keyName(KeyboardLayout layout,Command button) {
    return keyboardNames[layout][std::countr_zero(unsigned(button))];
}
template<typename Key>
auto keyboardMap(Key arrowLeft,Key arrowRight,Key arrowUp,Key arrowDown,Key space,Key leftShift,Key rightShift,auto letter) {
    std::array<std::array<Key,11>,3> keys{};
    for(auto layout:{Single,SharedLeft,SharedRight}) {
        for(int bit=0;bit<11;bit++) {
            auto name=keyboardNames[layout][bit];
            if(!name[1]) keys[layout][bit]=letter(name);
        }
        keys[layout][5]=layout==SharedRight?rightShift:leftShift;
        if(layout!=SharedRight) keys[layout][4]=space;
    }
    auto &arrows=keys[SharedRight];
    arrows[0]=arrowLeft;arrows[1]=arrowRight;arrows[2]=arrowUp;arrows[3]=arrowDown;
    return keys;
}
}
