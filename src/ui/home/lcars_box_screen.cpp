// SPDX-License-Identifier: GPL-3.0-or-later

#include "lcars/lcars_box_screen.h"

#include "ui_callback_helpers.h"
#include "ui_row_text.h"
#include "ui_utils.h"

#include "ams_state.h"
#include "core/observer_factory.h"
#include "core/static_panel_registry.h"
#include "core/static_subject_registry.h"
#include "core/subject.h"
#include "filament_op_dispatch.h"
#include "filament_op_execute.h"
#include "lcars/lcars_format.h"
#include "state/subject_macros.h"

#include <spdlog/spdlog.h>

#include <cstdio>
#include <helix-xml/src/xml/lv_xml.h>

namespace helix::lcars {

namespace {

constexpr const char* kLogTag = "[LcarsBox]";
constexpr int kNoSlotColor = 0x404040;

constexpr std::array<const char*, kBoxSlotsPerPage> kSlotTextNames{
    "lcars_box_slot_0_text", "lcars_box_slot_1_text", "lcars_box_slot_2_text",
    "lcars_box_slot_3_text"};
constexpr std::array<const char*, kBoxSlotsPerPage> kSlotColorNames{
    "lcars_box_slot_0_color", "lcars_box_slot_1_color", "lcars_box_slot_2_color",
    "lcars_box_slot_3_color"};
constexpr std::array<const char*, kBoxSlotsPerPage> kSlotEmptyNames{
    "lcars_box_slot_0_empty", "lcars_box_slot_1_empty", "lcars_box_slot_2_empty",
    "lcars_box_slot_3_empty"};
constexpr std::array<const char*, kBoxSlotsPerPage> kSlotSelectedNames{
    "lcars_box_slot_0_selected", "lcars_box_slot_1_selected", "lcars_box_slot_2_selected",
    "lcars_box_slot_3_selected"};

void register_int(SubjectManager& subjects, helix::Subject& s, const char* name, int value) {
    helix::subject_init_int(s, value);
    subjects.register_subject(&s, name);
    helix::xml::register_subject_in_current_scope(name, &s);
}

void register_string(SubjectManager& subjects, helix::Subject& s, char* buf, size_t size,
                     const char* name) {
    helix::subject_init_string(s, buf, nullptr, size, "");
    subjects.register_subject(&s, name);
    helix::xml::register_subject_in_current_scope(name, &s);
}

int slot_count() {
    return lv_subject_get_int(AmsState::instance().get_slot_count_subject());
}

/// "3 PLA", "3 EMPTY" or "3 ---" for a slot with no material set.
std::string slot_label(int slot, const SlotInfo& info) {
    std::string material = "---";
    if (info.status == SlotStatus::EMPTY) {
        material = "EMPTY";
    } else if (!info.material.empty()) {
        material = info.material.substr(0, 6);
    }
    return std::to_string(ui::lane_number(slot)) + " " + material;
}

} // namespace

SlotIdentityChoices box_choices_or_defaults(SlotIdentityChoices from_backend) {
    if (from_backend.materials.empty()) {
        from_backend.materials = {"PLA", "PETG", "ABS", "ASA", "TPU", "PA", "PC", "PLA-CF"};
    }
    if (from_backend.colors.empty()) {
        from_backend.colors = {0xFFFFFF, 0x000000, 0x808080, 0xE53935, 0xFB8C00, 0xFDD835,
                               0x43A047, 0x1E88E5, 0x8E24AA, 0xD81B60, 0x6D4C41, 0x00ACC1};
    }
    if (from_backend.brands.empty()) {
        from_backend.brands = {"Generic"};
    }
    return from_backend;
}

LcarsBoxScreen& get_lcars_box_screen() {
    return helix::lazy_global<LcarsBoxScreen>("LcarsBoxScreen");
}

void open_lcars_box() {
    get_lcars_box_screen().show(lv_screen_active());
}

void LcarsBoxScreen::init_subjects() {
    const bool fresh = init_subjects_guarded([this]() {
        INIT_SUBJECT_INT(lcars_box_mode, 0, subjects_, true);
        INIT_SUBJECT_STRING(lcars_box_title, "", subjects_, true);
        INIT_SUBJECT_STRING(lcars_box_material, "", subjects_, true);
        INIT_SUBJECT_STRING(lcars_box_brand, "", subjects_, true);
        INIT_SUBJECT_INT(lcars_box_color, kNoSlotColor, subjects_, true);
        INIT_SUBJECT_INT(lcars_box_empty, 1, subjects_, true);
        INIT_SUBJECT_STRING(lcars_box_note, "", subjects_, true);
        INIT_SUBJECT_INT(lcars_box_paged, 0, subjects_, true);
        INIT_SUBJECT_STRING(lcars_box_chooser_title, "", subjects_, true);
        for (int i = 0; i < kBoxSlotsPerPage; ++i) {
            register_string(subjects_, slot_text_[i], slot_text_buf_[i].data(),
                            slot_text_buf_[i].size(), kSlotTextNames[i]);
            register_int(subjects_, slot_color_[i], kSlotColorNames[i], kNoSlotColor);
            register_int(subjects_, slot_empty_[i], kSlotEmptyNames[i], 1);
            register_int(subjects_, slot_selected_[i], kSlotSelectedNames[i], 0);
        }
    });
    if (!fresh) {
        return;
    }
    StaticSubjectRegistry::instance().register_deinit(
        "LcarsBoxScreen", []() { get_lcars_box_screen().deinit_subjects(); });

    auto& ams = AmsState::instance();
    const SubjectLifetime ams_life = ams.get_subjects_lifetime();
    auto on_change = [](LcarsBoxScreen* self, int) { self->refresh(); };
    size_t i = 0;
    for (lv_subject_t* s : {ams.get_slot_count_subject(), ams.get_current_slot_subject(),
                            ams.get_slots_version_subject()}) {
        observers_[i++] = ui::observe<int>(s, this, on_change, ams_life, ui::Dispatch::Immediate);
    }
    refresh();
}

void LcarsBoxScreen::deinit_subjects() {
    for (auto& o : observers_) {
        o.reset();
    }
    deinit_subjects_base(subjects_);
}

void LcarsBoxScreen::register_callbacks() {
    lv_xml_register_event_cb(nullptr, "lcars_box_slot_cb", [](lv_event_t* e) {
        if (auto v = ui::event_user_int(e)) {
            auto& box = get_lcars_box_screen();
            box.select_slot(box_page_first(box.slot_) + *v);
        }
    });
    lv_xml_register_event_cb(nullptr, "lcars_box_material_cb", [](lv_event_t*) {
        get_lcars_box_screen().open_chooser(BoxField::Material);
    });
    lv_xml_register_event_cb(nullptr, "lcars_box_color_cb", [](lv_event_t*) {
        get_lcars_box_screen().open_chooser(BoxField::Colour);
    });
    lv_xml_register_event_cb(nullptr, "lcars_box_brand_cb", [](lv_event_t*) {
        get_lcars_box_screen().open_chooser(BoxField::Brand);
    });
    lv_xml_register_event_cb(nullptr, "lcars_box_pick_cb", [](lv_event_t* e) {
        if (auto v = ui::event_user_int(e)) {
            get_lcars_box_screen().pick(*v);
        }
    });
    lv_xml_register_event_cb(nullptr, "lcars_box_back_cb",
                             [](lv_event_t*) { get_lcars_box_screen().close_chooser(); });
    lv_xml_register_event_cb(nullptr, "lcars_box_next_cb",
                             [](lv_event_t*) { get_lcars_box_screen().select_next_box(); });
    lv_xml_register_event_cb(nullptr, "lcars_box_load_cb",
                             [](lv_event_t*) { get_lcars_box_screen().load(); });
    lv_xml_register_event_cb(nullptr, "lcars_box_unload_cb",
                             [](lv_event_t*) { get_lcars_box_screen().unload(); });
}

void LcarsBoxScreen::before_show() {
    mode_ = BoxField::None;
    lv_subject_set_int(&lcars_box_mode_, 0);
    set_note("");
    // Open on the slot feeding the toolhead, if there is one.
    const int current = lv_subject_get_int(AmsState::instance().get_current_slot_subject());
    slot_ = current >= 0 && current < slot_count() ? current : 0;
    refresh();
}

void LcarsBoxScreen::select_slot(int slot) {
    slot_ = slot >= 0 && slot < slot_count() ? slot : 0;
    set_note("");
    refresh();
}

void LcarsBoxScreen::select_next_box() {
    select_slot(box_next_page_slot(slot_, slot_count()));
}

void LcarsBoxScreen::refresh() {
    if (!are_subjects_initialized()) {
        return;
    }
    const int count = slot_count();
    if (slot_ >= count) {
        slot_ = 0;
    }
    AmsBackend* backend = AmsState::instance().get_backend();
    const int first = box_page_first(slot_);
    for (int v = 0; v < kBoxSlotsPerPage; ++v) {
        const int slot = first + v;
        SlotInfo info;
        info.status = SlotStatus::EMPTY;
        if (backend && slot < count) {
            info = backend->get_slot_info(slot);
        }
        const bool empty = slot >= count || info.status == SlotStatus::EMPTY;
        lv_subject_set_string(&slot_text_[v], slot < count ? slot_label(slot, info).c_str() : "");
        lv_subject_set_int(&slot_color_[v],
                           empty ? kNoSlotColor : static_cast<int>(info.color_rgb));
        lv_subject_set_int(&slot_empty_[v], empty ? 1 : 0);
        lv_subject_set_int(&slot_selected_[v], slot == slot_ ? 1 : 0);
    }
    lv_subject_set_int(&lcars_box_paged_, count > kBoxSlotsPerPage ? 1 : 0);

    SlotInfo info;
    if (backend && slot_ < count) {
        info = backend->get_slot_info(slot_);
    }
    lv_subject_set_string(&lcars_box_title_, box_slot_title(slot_).c_str());
    lv_subject_set_string(&lcars_box_material_,
                          info.material.empty() ? "---" : info.material.c_str());
    lv_subject_set_string(&lcars_box_brand_, info.brand.empty() ? "---" : info.brand.c_str());
    lv_subject_set_int(&lcars_box_color_, static_cast<int>(info.color_rgb));
    lv_subject_set_int(&lcars_box_empty_, info.status == SlotStatus::EMPTY ? 1 : 0);
}

void LcarsBoxScreen::open_chooser(BoxField field) {
    AmsBackend* backend = AmsState::instance().get_backend();
    choices_ =
        box_choices_or_defaults(backend ? backend->identity_choices() : SlotIdentityChoices{});
    mode_ = field;
    const char* title = field == BoxField::Material ? "MATERIAL"
                        : field == BoxField::Colour ? "COLOUR"
                                                    : "BRAND";
    lv_subject_set_string(&lcars_box_chooser_title_, title);
    fill_choices();
    lv_subject_set_int(&lcars_box_mode_, static_cast<int>(field));
}

void LcarsBoxScreen::fill_choices() {
    lv_obj_t* root = get_root();
    lv_obj_t* list = root ? lv_obj_find_by_name(root, "lcars_box_choices") : nullptr;
    if (list == nullptr) {
        return;
    }
    helix::ui::safe_clean_children(list);
    // DECLARATIVE_OK: data list; each row's markup and callback live in its component.
    if (mode_ == BoxField::Colour) {
        for (size_t i = 0; i < choices_.colors.size(); ++i) {
            char hex[10];
            std::snprintf(hex, sizeof(hex), "0x%06X", choices_.colors[i] & 0xFFFFFFu);
            const std::string index = std::to_string(i);
            const char* attrs[] = {"index", index.c_str(), "swatch", hex, nullptr};
            lv_xml_create(list, "lcars_box_choice_color", attrs);
        }
        return;
    }
    const auto& names = mode_ == BoxField::Material ? choices_.materials : choices_.brands;
    for (size_t i = 0; i < names.size(); ++i) {
        const std::string index = std::to_string(i);
        const char* attrs[] = {"index", index.c_str(), nullptr};
        auto* row = static_cast<lv_obj_t*>(lv_xml_create(list, "lcars_box_choice_text", attrs));
        // Names come from the firmware's list and may start with '#'.
        helix::ui::set_row_label_text(row, "choice_label", names[i].c_str());
    }
}

void LcarsBoxScreen::pick(int index) {
    AmsBackend* backend = AmsState::instance().get_backend();
    if (backend == nullptr || slot_ >= slot_count() || index < 0) {
        close_chooser();
        return;
    }
    const SlotInfo original = backend->get_slot_info(slot_);
    SlotInfo edited = original;
    const auto at = static_cast<size_t>(index);
    switch (mode_) {
    case BoxField::Material:
        if (at >= choices_.materials.size()) {
            return;
        }
        edited.material = choices_.materials[at];
        break;
    case BoxField::Colour:
        if (at >= choices_.colors.size()) {
            return;
        }
        edited.color_rgb = choices_.colors[at];
        edited.color_name.clear();
        edited.multi_color_hexes.clear();
        break;
    case BoxField::Brand:
        if (at >= choices_.brands.size()) {
            return;
        }
        edited.brand = choices_.brands[at];
        break;
    case BoxField::None:
        return;
    }
    // A hand-set identity is no longer a catalog product or a Spoolman spool,
    // whose own material, colour and brand would otherwise win.
    edited.catalog_id.clear();
    edited.product_name.clear();
    edited.spoolman_id = 0;
    const AmsError err = AmsState::instance().commit_slot_edit(slot_, original, edited);
    if (err.success()) {
        spdlog::info("{} Slot {} saved: {} / #{:06X} / {}", kLogTag, slot_, edited.material,
                     edited.color_rgb, edited.brand);
        set_note("SAVED");
    } else {
        spdlog::warn("{} Slot {} edit refused: {}", kLogTag, slot_, err.technical_msg);
        set_note(err.user_msg.empty() ? "NOT SAVED" : err.user_msg);
    }
    close_chooser();
}

void LcarsBoxScreen::close_chooser() {
    mode_ = BoxField::None;
    lv_subject_set_int(&lcars_box_mode_, 0);
    refresh();
}

void LcarsBoxScreen::load() {
    AmsBackend* backend = AmsState::instance().get_backend();
    if (backend == nullptr || slot_ >= slot_count()) {
        return;
    }
    const AmsAction action = backend->get_system_info().action;
    if (action != AmsAction::IDLE && action != AmsAction::ERROR) {
        set_note("BOX BUSY");
        return;
    }
    set_note("LOADING");
    helix::ui::execute_filament_load(backend, slot_, kLogTag);
}

void LcarsBoxScreen::unload() {
    AmsBackend* backend = AmsState::instance().get_backend();
    if (backend == nullptr || slot_ >= slot_count()) {
        return;
    }
    const AmsSystemInfo info = backend->get_system_info();
    if (info.action != AmsAction::IDLE && info.action != AmsAction::ERROR) {
        set_note("BOX BUSY");
        return;
    }
    const bool loaded = helix::ui::unload_target_is_loaded(
        slot_, backend->slot_is_actively_loaded(slot_),
        backend->slot_has_filament_at_toolhead(slot_), slot_ == backend->get_current_slot(),
        info.filament_loaded, backend->toolhead_filament_unaccounted().value_or(false));
    set_note("UNLOADING");
    helix::ui::execute_filament_unload(backend, slot_, loaded, kLogTag);
}

void LcarsBoxScreen::set_note(const std::string& text) {
    if (are_subjects_initialized()) {
        lv_subject_set_string(&lcars_box_note_, text.c_str());
    }
}

} // namespace helix::lcars
