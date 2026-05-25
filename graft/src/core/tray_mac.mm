#import <Cocoa/Cocoa.h>
#include "tray.h"
#include <unordered_map>

#ifdef __APPLE__

@interface GraftTrayHandler : NSObject
@property (nonatomic, copy) graft::tray::TrayCallback callback;
@property (nonatomic, assign) std::unordered_map<int, std::string>* id_map;
- (void)onTrayItemClicked:(NSMenuItem*)sender;
@end

@implementation GraftTrayHandler
- (void)onTrayItemClicked:(NSMenuItem*)sender {
    if (self.callback && self.id_map) {
        int cmd_id = (int)sender.tag;
        if (self.id_map->count(cmd_id)) {
            self.callback((*self.id_map)[cmd_id]);
        }
    }
}
@end

namespace graft {
namespace tray {

static NSStatusItem* g_status_item = nil;
static GraftTrayHandler* g_handler = nil;
static std::unordered_map<int, std::string> g_id_map;
static int g_next_id = 1;

static NSMenu* create_ns_tray_menu(const std::vector<MenuItem>& items) {
    NSMenu* menu = [[NSMenu alloc] initWithTitle:@""];
    [menu setAutoenablesItems:NO];

    for (const auto& item : items) {
        if (item.is_separator) {
            [menu addItem:[NSMenuItem separatorItem]];
        } else {
            NSMenuItem* ns_item = [[NSMenuItem alloc] initWithTitle:[NSString stringWithUTF8String:item.text.c_str()]
                                                            action:@selector(onTrayItemClicked:)
                                                     keyEquivalent:@""];
            
            [ns_item setTarget:g_handler];
            
            if (!item.submenu.empty()) {
                NSMenu* submenu = create_ns_tray_menu(item.submenu);
                [ns_item setSubmenu:submenu];
            } else {
                int cmd_id = g_next_id++;
                g_id_map[cmd_id] = item.id;
                [ns_item setTag:cmd_id];
            }

            [ns_item setEnabled:!item.is_disabled];
            [ns_item setState:item.is_checked ? NSControlStateValueOn : NSControlStateValueOff];
            [menu addItem:ns_item];
        }
    }

    return menu;
}

bool init(const std::string& icon_path, const std::string& tooltip) {
    if (g_status_item) return true;

    g_status_item = [[NSStatusBar systemStatusBar] statusItemWithLength:NSVariableStatusItemLength];
    [g_status_item setToolTip:[NSString stringWithUTF8String:tooltip.c_str()]];

    NSImage* image = [[NSImage alloc] initWithContentsOfFile:[NSString stringWithUTF8String:icon_path.c_str()]];
    if (image) {
        [image setTemplate:YES]; // Adjust for dark/light mode automatically
        [[g_status_item button] setImage:image];
    }

    return true;
}

void set_menu(const std::vector<MenuItem>& items, TrayCallback callback) {
    if (!g_status_item) return;

    if (!g_handler) g_handler = [[GraftTrayHandler alloc] init];
    g_handler.callback = callback;
    g_handler.id_map = &g_id_map;
    g_id_map.clear();
    g_next_id = 1;

    NSMenu* menu = create_ns_tray_menu(items);
    [g_status_item setMenu:menu];
}

void cleanup() {
    if (g_status_item) {
        [[NSStatusBar systemStatusBar] removeStatusItem:g_status_item];
        g_status_item = nil;
    }
}

} // namespace tray
} // namespace graft
#endif
