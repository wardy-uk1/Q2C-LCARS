// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

/// Q2C-LCARS sidebar: the LCARS menu kept beside every screen opened from LCARS
/// Home (panels and overlays alike), in place of the stock nav bar. It lives on
/// the top layer, under the E-stop and pop-ups, because an overlay's backdrop is a
/// snapshot of the screen and would leave a copy of the menu there that cannot
/// be tapped. Which block is lit, and whether it shows at all, follow the
/// navigation subjects (lcars_format.h: sidebar_block_for, sidebar_visible).

#include "ui_widget_ref.h"

#include "core/observer_guard.h"
#include "lvgl.h"
#include "subject_managed_panel.h"

#include <array>

namespace helix::lcars {

class LcarsSidebar {
  public:
    static LcarsSidebar& instance();

    /// lcars_sidebar_visible and lcars_sidebar_block (0 none, 2..6 a menu block).
    /// Before the sidebar's XML is created: a binding to a missing subject is
    /// skipped for good.
    void init_subjects();
    void deinit_subjects();

    /// Create the sidebar on the top layer (at its back) and start following the
    /// navigation. Idempotent.
    void attach();
    void detach();

    /// Register lcars_sb_*_cb with the XML engine. Idempotent.
    static void register_callbacks();

  private:
    LcarsSidebar() = default;
    void refresh();

    bool initialized_ = false;
    SubjectManager subjects_;
    helix::Subject lcars_sidebar_visible_{};
    helix::Subject lcars_sidebar_block_{};
    helix::ui::WidgetRef widget_;
    std::array<ObserverGuard, 3> observers_{};
};

} // namespace helix::lcars
