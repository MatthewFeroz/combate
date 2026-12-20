#import <Cocoa/Cocoa.h>

static void fail(NSString *reason) {
    NSAlert *alert = [[NSAlert alloc] init];
    alert.messageText = @"Combate could not start";
    alert.informativeText = reason;
    [alert runModal];
    exit(1);
}

int main(void) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        NSBundle *bundle = NSBundle.mainBundle;
        NSURL *game = [bundle.bundleURL URLByAppendingPathComponent:@"Contents/Helpers/Combate.app"];
        NSBundle *payload = [NSBundle bundleWithURL:game];
        NSString *identity = [bundle objectForInfoDictionaryKey:@"CombatePayload"];
        if (![payload.bundleIdentifier isEqualToString:identity] || !payload.executableURL) {
            fail(@"This copy is incomplete. Keep the game inside the original app bundle.");
        }
        NSWorkspaceOpenConfiguration *options = [NSWorkspaceOpenConfiguration configuration];
        NSString *folder = [NSString stringWithFormat:@"-UserDir=%@/Library/Containers/%@/Data/Library/Caches/Combate/",
                            NSHomeDirectory(), identity];
        NSRect visible = NSScreen.mainScreen.visibleFrame;
        NSInteger units = MIN(90, MIN((NSWidth(visible)-32)/16, (NSHeight(visible)-64)/9));
        if (units <= 0) units = 80;
        NSArray *flags = [bundle objectForInfoDictionaryKey:@"CombateArguments"];
        options.arguments = [flags arrayByAddingObjectsFromArray:@[folder,
            [NSString stringWithFormat:@"-ResX=%ld", (long)units*16],
            [NSString stringWithFormat:@"-ResY=%ld", (long)units*9]]];
        options.createsNewApplicationInstance = NO;
        [NSWorkspace.sharedWorkspace openApplicationAtURL:game configuration:options
                                       completionHandler:^(NSRunningApplication *app, NSError *error) {
            dispatch_async(dispatch_get_main_queue(), ^{
                if (!app) fail(error.localizedDescription ?: @"macOS could not open the game.");
                [NSApp terminate:nil];
            });
        }];
        [NSApp run];
    }
    return 0;
}
