#include "FileDialog.h"
#import <Cocoa/Cocoa.h>

namespace FileDialog {

std::string openImageDialog() {
    @autoreleasepool {
        NSOpenPanel* panel = [NSOpenPanel openPanel];
        panel.canChooseFiles = YES;
        panel.canChooseDirectories = NO;
        panel.allowsMultipleSelection = NO;
        panel.allowedFileTypes = @[@"png", @"jpg", @"jpeg", @"bmp", @"tga", @"gif"];
        panel.message = @"Choose an image to turn into glowing dust";

        // Bring the panel to front even though GLFW's window isn't a
        // standard NSApp-activated window.
        [NSApp activateIgnoringOtherApps:YES];

        NSModalResponse result = [panel runModal];
        if (result == NSModalResponseOK && panel.URL != nil) {
            return std::string(panel.URL.path.UTF8String);
        }
        return std::string();
    }
}

}
