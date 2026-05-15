#include "menu.h"
#include "webview/window_manager.h"
#include "core/logger.h"

#ifdef __linux__
#include <gtk/gtk.h>
#include <unordered_map>

namespace graft {
namespace menu {

struct MenuContext {
    MenuCallback callback;
    std::unordered_map<int, std::string> id_map;
    int next_id = 1;
};

static MenuContext g_context;

static void on_menu_item_clicked(GtkMenuItem* item, gpointer user_data) {
    int cmd_id = GPOINTER_TO_INT(user_data);
    if (g_context.callback && g_context.id_map.count(cmd_id)) {
        g_context.callback(g_context.id_map[cmd_id]);
    }
}

static GtkWidget* create_gtk_menu(const std::vector<MenuItem>& items, bool is_bar) {
    GtkWidget* menu_widget = is_bar ? gtk_menu_bar_new() : gtk_menu_new();

    for (const auto& item : items) {
        GtkWidget* gtk_item = nullptr;

        if (item.is_separator) {
            gtk_item = gtk_separator_menu_item_new();
        } else {
            gtk_item = gtk_menu_item_new_with_label(item.text.c_str());

            if (!item.submenu.empty()) {
                GtkWidget* submenu = create_gtk_menu(item.submenu, false);
                gtk_menu_item_set_submenu(GTK_MENU_ITEM(gtk_item), submenu);
            } else {
                int cmd_id = g_context.next_id++;
                g_context.id_map[cmd_id] = item.id;
                g_signal_connect(gtk_item, "activate", G_CALLBACK(on_menu_item_clicked), GINT_TO_POINTER(cmd_id));
            }

            gtk_widget_set_sensitive(gtk_item, !item.is_disabled);
        }

        gtk_menu_shell_append(GTK_MENU_SHELL(menu_widget), gtk_item);
    }

    return menu_widget;
}

bool set_window_menu(const std::string& window_id, const std::vector<MenuItem>& items, MenuCallback callback) {
    GtkWidget* window = (GtkWidget*)WindowManager::instance().getHandle(window_id);
    if (!window) return false;

    g_context.callback = callback;
    g_context.id_map.clear();
    g_context.next_id = 1;

    GtkWidget* menu_bar = create_gtk_menu(items, true);
    
    // In GTK, we typically add the menu bar to a VBox that also contains the WebView
    // Since our WebView implementation might have just added the WebView to the window,
    // we might need to refactor how widgets are packed.
    // For now, let's just try to prepend it to the window container.
    GtkWidget* vbox = gtk_bin_get_child(GTK_BIN(window));
    if (GTK_IS_BOX(vbox)) {
        gtk_box_pack_start(GTK_BOX(vbox), menu_bar, FALSE, FALSE, 0);
        gtk_box_reorder_child(GTK_BOX(vbox), menu_bar, 0);
    } else {
        // If it's just the webview, we should wrap it.
        // This is a bit simplified; real implementation would ensure a stable layout.
        GLOG_WARN("Linux Menu: Window child is not a box, menu might not show correctly");
    }

    gtk_widget_show_all(menu_bar);
    return true;
}

bool show_context_menu(const std::string& window_id, const std::vector<MenuItem>& items, MenuCallback callback) {
    g_context.callback = callback;
    GtkWidget* menu = create_gtk_menu(items, false);
    gtk_widget_show_all(menu);
    gtk_menu_popup_at_pointer(GTK_MENU(menu), nullptr);
    return true;
}

void handle_command(const std::string& window_id, int command_id) {
    // Not used on Linux as we use signals directly
}

} // namespace menu
} // namespace graft
#endif
