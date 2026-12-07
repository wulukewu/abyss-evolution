// macOS Dock icon for the unbundled executable (see macos_dock_icon.hpp).
#include "macos_dock_icon.hpp"

#import <AppKit/AppKit.h>

namespace abyss {

void set_macos_dock_icon(std::span<const unsigned char> image_bytes) {
    if (image_bytes.empty()) return;
    @autoreleasepool {
        NSData* data = [NSData dataWithBytes:image_bytes.data() length:image_bytes.size()];
        NSImage* image = [[NSImage alloc] initWithData:data];
        if (image == nil) return;
        [NSApplication sharedApplication].applicationIconImage = image;
#if !__has_feature(objc_arc)
        [image release];  // the application keeps its own reference
#endif
    }
}

}  // namespace abyss
