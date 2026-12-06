// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

/// Q2C-LCARS BOX screen: the filament box's slots in LCARS style, opened from
/// the BOX block of the LCARS menu. Pick a slot, then set its material, colour
/// and brand from what the box's firmware keeps (AmsBackend::identity_choices),
/// or load and unload it through the same path every other surface uses.

#include "ams_backend.h"
#include "core/observer_guard.h"
#include "helix_type_tag.h"
#include "overlay_base.h"
#include "subject_managed_panel.h"

#include <array>
#include <string>

namespace helix::lcars {

/// What the screen shows: the slot (None) or a chooser for one field.
enum class BoxField { None = 0, Material = 1, Colour = 2, Brand = 3 };

/// @p from_backend's lists, with general ones in place of any it leaves empty
/// (a firmware that takes free-form values still gets something to pick).
SlotIdentityChoices box_choices_or_defaults(SlotIdentityChoices from_backend);

class LcarsBoxScreen : public OverlayBase {
  public:
    HELIX_KIND_TAG(LcarsBoxScreen)

    const char* get_name() const override {
        return "LCARS Box";
    }
    const char* xml_component() const override {
        return "lcars_box_overlay";
    }

    /// lcars_box_* subjects and the AmsState observers that keep them current.
    void init_subjects() override;
    void deinit_subjects();
    /// lcars_box_*_cb. Idempotent.
    void register_callbacks() override;

    /// Show @p slot (a storage index); out of range picks the first.
    void select_slot(int slot);
    /// Replace the slot view with the choices for @p field.
    void open_chooser(BoxField field);
    /// Save choice @p index of the open chooser to the slot, then go back.
    void pick(int index);
    /// Back to the slot view without saving.
    void close_chooser();
    void select_next_box();
    void load();
    void unload();

    /// Re-read the slots from AmsState.
    void refresh();

    /// Tests build the component directly rather than through show().
    void set_root_for_test(lv_obj_t* root) {
        overlay_root_ = root;
    }

  protected:
    void before_show() override;

  private:
    void fill_choices();
    void set_note(const std::string& text);

    SubjectManager subjects_;
    helix::Subject lcars_box_mode_{};
    helix::Subject lcars_box_title_{};
    helix::Subject lcars_box_material_{};
    helix::Subject lcars_box_brand_{};
    helix::Subject lcars_box_color_{};
    helix::Subject lcars_box_empty_{};
    helix::Subject lcars_box_note_{};
    helix::Subject lcars_box_paged_{};
    helix::Subject lcars_box_chooser_title_{};
    std::array<helix::Subject, 4> slot_text_{};
    std::array<helix::Subject, 4> slot_color_{};
    std::array<helix::Subject, 4> slot_empty_{};
    std::array<helix::Subject, 4> slot_selected_{};
    char lcars_box_title_buf_[32] = {};
    char lcars_box_material_buf_[64] = {};
    char lcars_box_brand_buf_[64] = {};
    char lcars_box_note_buf_[160] = {};
    char lcars_box_chooser_title_buf_[32] = {};
    std::array<std::array<char, 32>, 4> slot_text_buf_{};

    int slot_ = 0;
    BoxField mode_ = BoxField::None;
    SlotIdentityChoices choices_;
    std::array<ObserverGuard, 3> observers_{};
};

LcarsBoxScreen& get_lcars_box_screen();

/// Open the BOX screen on the active screen.
void open_lcars_box();

} // namespace helix::lcars
