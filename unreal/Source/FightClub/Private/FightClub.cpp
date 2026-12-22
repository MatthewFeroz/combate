#include "HAL/LowLevelMemTracker.h"
#include "Modules/ModuleManager.h"

#if PLATFORM_MAC && IS_MONOLITHIC && ENABLE_LOW_LEVEL_MEM_TRACKER
#include <CoreFoundation/CoreFoundation.h>
#include <unistd.h>

static void Observe(CFStringRef Event,CFNotificationCallback Callback) {
    CFNotificationCenterAddObserver(CFNotificationCenterGetLocalCenter(),nullptr,Callback,Event,nullptr,
        CFNotificationSuspensionBehaviorDeliverImmediately);
}

static void HoldMainThreadUntilMemoryTrackerStops(CFNotificationCenterRef,void*,CFNotificationName,const void*,CFDictionaryRef) {
    const CFAbsoluteTime Limit=CFAbsoluteTimeGetCurrent()+5;
    while(FLowLevelMemTracker::IsEnabled()&&CFAbsoluteTimeGetCurrent()<Limit) usleep(200);
}

static const bool ObservesLaunch=[] {
    Observe(CFSTR("NSApplicationWillFinishLaunchingNotification"),[](CFNotificationCenterRef,void*,CFNotificationName,const void*,CFDictionaryRef) {
        Observe(CFSTR("NSApplicationDidFinishLaunchingNotification"),HoldMainThreadUntilMemoryTrackerStops);
    });
    return true;
}();
#endif

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, FightClub, "FightClub");
