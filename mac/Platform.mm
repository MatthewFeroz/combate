#import <Foundation/Foundation.h>
#import <GameController/GameController.h>
#include "Platform.hpp"

namespace fl {
void platformInit() {
    NSString *path=NSBundle.mainBundle.resourcePath;
    if([NSFileManager.defaultManager fileExistsAtPath:[path stringByAppendingPathComponent:@"assets/kai.mesh"]])
        [NSFileManager.defaultManager changeCurrentDirectoryPath:path];
    GCController.shouldMonitorBackgroundEvents=NO;
}
void readPads(int *pads) {
    static __weak GCController *slots[2];
    NSArray<GCController *> *connected=GCController.controllers;
    for(int index:{0,1}) if(slots[index]&&![connected containsObject:slots[index]]) slots[index]=nil;
    for(GCController *controller in connected) {
        if(!controller.extendedGamepad||controller==slots[0]||controller==slots[1]) continue;
        if(!slots[0]) slots[0]=controller;
        else if(!slots[1]) slots[1]=controller;
    }
    for(int index:{0,1}) {
        GCExtendedGamepad *pad=slots[index].extendedGamepad;
        if(!pad) continue;
        int keys=PadPresent;
        float horizontal=pad.leftThumbstick.xAxis.value,vertical=pad.leftThumbstick.yAxis.value;
        if(pad.dpad.left.pressed||horizontal<-.37f) keys|=Left;
        if(pad.dpad.right.pressed||horizontal>.37f) keys|=Right;
        if(pad.dpad.up.pressed||vertical>.37f) keys|=Far;
        if(pad.dpad.down.pressed||vertical<-.37f) keys|=Near;
        if(pad.leftTrigger.value>.31f) keys|=Duck;
        if(pad.rightShoulder.pressed||pad.rightTrigger.value>.31f) keys|=Guard;
        if(pad.buttonX.pressed) keys|=Jab;
        if(pad.buttonY.pressed) keys|=Cross;
        if(pad.buttonA.pressed) keys|=Low;
        if(pad.buttonB.pressed) keys|=Kick;
        if(pad.leftShoulder.pressed) keys|=Throw;
        if(pad.buttonMenu.pressed) keys|=PadStart;
        if(pad.buttonOptions.pressed) keys|=PadSelect;
        pads[index]=keys;
    }
}
}
