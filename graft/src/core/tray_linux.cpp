#include "tray.h"
#include "core/logger.h"

#ifdef __linux__
#include <gtk/gtk.h>
#include <unordered_map>

namespace graft {
namespace tray {

struct TrayContext {
    GtkStatusIcon* icon = nullptr;
    TrayCallback callback;
    std::unordered_map<int, std::string> id_map;
    int next_id = 1;
};

static TrayContext g_context;

static void on_tray_menu_item_clicked(GtkMenuItem* item, gpointer user_data) {
    int cmd_id = GPOINTER_TO_INT(user_data);
    if (g_context.callback && g_context.id_map.count(cmd_id)) {
        g_context.callback(g_context.id_map[cmd_id]);
    }
}

static GtkWidget* create_gtk_tray_menu(const std::vector<MenuItem>& items) {
    GtkWidget* menu = gtk_menu_new();

    for (const auto& item : items) {
        GtkWidget* gtk_item = nullptr;

        if (item.is_separator) {
            gtk_item = gtk_separator_menu_item_new();
        } else {
            gtk_item = gtk_menu_item_new_with_label(item.text.c_str());

            if (!item.submenu.empty()) {
                GtkWidget* submenu = create_gtk_tray_menu(item.submenu);
                gtk_menu_item_set_submenu(GTK_MENU_ITEM(gtk_item), submenu);
            } else {
                int cmd_id = g_context.next_id++;
                g_context.id_map[cmd_id] = item.id;
                g_signal_connect(gtk_item, "activate", G_CALLBACK(on_tray_menu_item_clicked), GINT_TO_POINTER(cmd_id));
            }

            gtk_widget_set_sensitive(gtk_item, !item.is_disabled);
        }

        gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_item);
    }

    return menu;
}

static void on_tray_popup(GtkStatusIcon* status_icon, guint button, guint activate_time, gpointer user_data) {
    GtkWidget* menu = (GtkWidget*)user_data;
    if (menu) {
        gtk_widget_show_all(menu);
        gtk_menu_popup(GTK_MENU(menu), nullptr, nullptr, gtk_status_icon_position_menu, status_icon, button, activate_time);
    }
}

bool init(const std::string& icon_path, const std::string& tooltip) {
    if (g_context.icon) return true;

    g_context.icon = gtk_status_icon_new_from_file(icon_path.c_str());
    if (!g_context.icon) {
        GLOG_ERROR("Failed to create Linux tray icon from: " + icon_path);
        return false;
    }

    gtk_status_icon_set_tooltip_text(g_context.icon, tooltip.c_str());
    gtk_status_icon_set_visible(g_context.icon, TRUE);

    return true;
}

void set_menu(const std::vector<MenuItem>& items, TrayCallback callback) {
    if (!g_context.icon) return;

    g_context.callback = callback;
    g_context.id_map.clear();
    g_context.next_id = 1;

    GtkWidget* menu = create_gtk_tray_menu(items);
    g_signal_connect(g_context.icon, "popup-menu", G_CALLBACK(on_tray_popup), menu);
}

void cleanup() {
    if (g_context.icon) {
        g_object_unref(g_context.icon);
        g_context.icon = nullptr;
    }
}

} // namespace tray
} // namespace graft
#endif
