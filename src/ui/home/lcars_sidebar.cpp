// SPDX-License-Identifier: GPL-3.0-or-later

#include "lcars/lcars_sidebar.h"

#include "ui_nav.h"
#include "ui_overlay_temp_graph.h"

#include "core/observer_factory.h"
#include "core/static_subject_registry.h"
#include "core/update_queue.h"
#include "display_settings_manager.h"
#include "lcars/lcars_box_screen.h"
#include "lcars/lcars_format.h"
#include "src/ui/panel_widgets/motion_widget.h"
#include "state/subject_macros.h"

#include <spdlog/spdlog.h>

#include <helix-xml/src/xml/lv_xml.h>

namespace helix::lcars {

namespace {

int xml_subject_int_or(const char* name, int fallback) {
    lv_subject_t* s = lv_xml_get_subject(nullptr, name);
    return s ? lv_subject_get_int(s) : fallback;
}

/// Close whatever is open and go Home, then (queued behind that) open an
/// overlay there, so a jump from one screen to another never stacks them.
void go_home_then(void (*open)()) {
    nav::request_panel(PanelId::Home);
    helix::ui::queue_update("LcarsSidebar::jump", [open]() { open(); });
}

} // namespace

LcarsSidebar& LcarsSidebar::instance() {
    static LcarsSidebar sidebar;
    return sidebar;
}

void LcarsSidebar::init_subjects() {
    if (initialized_) {
        return;
    }
    INIT_SUBJECT_INT(lcars_sidebar_visible, 0, subjects_, true);
    INIT_SUBJECT_INT(lcars_sidebar_block, 0, subjects_, true);
    initialized_ = true;
    StaticSubjectRegistry::instance().register_deinit(
        "LcarsSidebar", []() { LcarsSidebar::instance().deinit_subjects(); });
}

void LcarsSidebar::deinit_subjects() {
    if (!initialized_) {
        return;
    }
    detach();
    subjects_.deinit_all();
    initialized_ = false;
}

void LcarsSidebar::attach() {
    init_subjects();
    if (widget_.get() == nullptr) {
        widget_ = static_cast<lv_obj_t*>(lv_xml_create(lv_layer_top(), "lcars_sidebar", nullptr));
        if (widget_.get() == nullptr) {
            spdlog::error("[LcarsSidebar] Could not create the sidebar");
            return;
        }
        // At the back of the top layer: the E-stop, toasts and modals stay above.
        lv_obj_move_to_index(widget_, 0);
    }

    auto on_change = [](LcarsSidebar* self, int) { self->refresh(); };
    const SubjectLifetime nav_life = nav::subjects_lifetime();
    size_t i = 0;
    observers_[i++] = ui::observe<int>(nav::active_panel_subject(), this, on_change, nav_life,
                                       ui::Dispatch::Immediate);
    if (lv_subject_t* top = lv_xml_get_subject(nullptr, "nav_top_overlay")) {
        observers_[i++] = ui::observe<const char*>(
            top, this, [](LcarsSidebar* self, const char*) { self->refresh(); }, nav_life,
            ui::Dispatch::Immediate);
    }
    if (lv_subject_t* style = lv_xml_get_subject(nullptr, "settings_lcars_style")) {
        observers_[i++] = ui::observe<int>(
            style, this, on_change, DisplaySettingsManager::instance().get_subjects_lifetime(),
            ui::Dispatch::Immediate);
    }
    refresh();
}

void LcarsSidebar::detach() {
    for (auto& o : observers_) {
        o.reset();
    }
}

void LcarsSidebar::refresh() {
    const auto style = static_cast<LcarsStyle>(xml_subject_int_or("settings_lcars_style", 2));
    const bool portrait = xml_subject_int_or("ui_is_portrait", 0) == 1;
    const int panel = xml_subject_int_or("active_panel", 0);
    lv_subject_t* top_subject = lv_xml_get_subject(nullptr, "nav_top_overlay");
    const char* top = top_subject ? lv_subject_get_string(top_subject) : "";

    // Print Status brings its own elbow menu, also under whatever opens over it.
    lv_obj_t* print_status = lv_obj_find_by_name(lv_screen_active(), "print_status_panel");
    const bool print_status_open = print_status != nullptr && nav::is_in_stack(print_status);
    lv_subject_set_int(&lcars_sidebar_visible_,
                       sidebar_visible(style, portrait, panel, top, print_status_open) ? 1 : 0);
    lv_subject_set_int(&lcars_sidebar_block_, sidebar_block_for(panel, top));
}

void LcarsSidebar::register_callbacks() {
    lv_xml_register_event_cb(nullptr, "lcars_sb_status_cb",
                             [](lv_event_t*) { nav::request_panel(PanelId::Home); });
    lv_xml_register_event_cb(nullptr, "lcars_sb_motion_cb", [](lv_event_t*) {
        go_home_then([]() { open_motion_controls(lv_screen_active()); });
    });
    lv_xml_register_event_cb(nullptr, "lcars_sb_temps_cb", [](lv_event_t*) {
        go_home_then([]() {
            get_global_temp_graph_overlay().open(TempGraphOverlay::Mode::Nozzle,
                                                 lv_screen_active());
        });
    });
    lv_xml_register_event_cb(nullptr, "lcars_sb_box_cb",
                             [](lv_event_t*) { go_home_then([]() { open_lcars_box(); }); });
    lv_xml_register_event_cb(nullptr, "lcars_sb_filament_cb",
                             [](lv_event_t*) { nav::request_panel(PanelId::Filament); });
    lv_xml_register_event_cb(nullptr, "lcars_sb_config_cb",
                             [](lv_event_t*) { nav::request_panel(PanelId::Settings); });
}

} // namespace helix::lcars
