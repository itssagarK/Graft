#import <Cocoa/Cocoa.h>
#include "menu.h"
#include "webview/window_manager.h"
#include <unordered_map>

#ifdef __APPLE__

@interface GraftMenuHandler : NSObject
@property (nonatomic, copy) graft::menu::MenuCallback callback;
@property (nonatomic, assign) std::unordered_map<int, std::string>* id_map;
- (void)onMenuItemClicked:(NSMenuItem*)sender;
@end

@implementation GraftMenuHandler
- (void)onMenuItemClicked:(NSMenuItem*)sender {
    if (self.callback && self.id_map) {
        int cmd_id = (int)sender.tag;
        if (self.id_map->count(cmd_id)) {
            self.callback((*self.id_map)[cmd_id]);
        }
    }
}
@end

namespace graft {
namespace menu {

static GraftMenuHandler* g_handler = nil;
static std::unordered_map<int, std::string> g_id_map;
static int g_next_id = 1;

static NSMenu* create_ns_menu(const std::vector<MenuItem>& items) {
    NSMenu* menu = [[NSMenu alloc] initWithTitle:@""];
    [menu setAutoenablesItems:NO];

    for (const auto& item : items) {
        if (item.is_separator) {
            [menu addItem:[NSMenuItem separatorItem]];
        } else {
            NSMenuItem* ns_item = [[NSMenuItem alloc] initWithTitle:[NSString stringWithUTF8String:item.text.c_str()]
                                                            action:@selector(onMenuItemClicked:)
                                                     keyEquivalent:[NSString stringWithUTF8String:item.accelerator.c_str()]];
            
            [ns_item setTarget:g_handler];
            
            if (!item.submenu.empty()) {
                NSMenu* submenu = create_ns_menu(item.submenu);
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

bool set_window_menu(const std::string& window_id, const std::vector<MenuItem>& items, MenuCallback callback) {
    if (!g_handler) g_handler = [[GraftMenuHandler alloc] init];
    g_handler.callback = callback;
    g_handler.id_map = &g_id_map;
    g_id_map.clear();
    g_next_id = 1;

    NSMenu* main_menu = create_ns_menu(items);
    [NSApp setMainMenu:main_menu];
    return true;
}

bool show_context_menu(const std::string& window_id, const std::vector<MenuItem>& items, MenuCallback callback) {
    if (!g_handler) g_handler = [[GraftMenuHandler alloc] init];
    g_handler.callback = callback;
    g_handler.id_map = &g_id_map;
    // Note: This simple implementation doesn't handle nested context IDs perfectly if called rapidly
    
    NSMenu* menu = create_ns_menu(items);
    [NSMenu popUpContextMenu:menu withEvent:[NSApp currentEvent] forView:[[NSApp mainWindow] contentView]];
    return true;
}

void handle_command(const std::string& window_id, int command_id) {}

} // namespace menu
} // namespace graft
#endif
