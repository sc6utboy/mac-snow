#import <AppKit/AppKit.h>

#import "app_delegate.h"

int main() {
    @autoreleasepool {
        NSApplication* app = NSApplication.sharedApplication;
        static AppDelegate* delegate = [[AppDelegate alloc] init];
        app.delegate = delegate;
        [app run];
    }
    return 0;
}
