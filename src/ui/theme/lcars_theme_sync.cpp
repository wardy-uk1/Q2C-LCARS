// SPDX-License-Identifier: GPL-3.0-or-later

#include "lcars/lcars_theme_sync.h"

#include "config.h"
#include "core/observer_factory.h"
#include "display_settings_manager.h"
#include "theme_loader.h"
#include "theme_manager.h"

#include <spdlog/spdlog.h>

namespace helix::lcars {

namespace {
constexpr const char* kPrevThemeKey = "/display/lcars_prev_theme";
constexpr const char* kAppliedStyleKey = "/display/lcars_applied_style";
} // namespace

bool is_lcars_theme(const std::string& name) {
    return name.rfind("lcars-", 0) == 0;
}

std::string theme_for_style(LcarsStyle style, const std::string& saved_theme) {
    switch (style) {
    case LcarsStyle::Century24:
        return "lcars-24th";
    case LcarsStyle::Century25:
        return "lcars-25th";
    case LcarsStyle::Off:
        break;
    }
    if (saved_theme.empty() || is_lcars_theme(saved_theme)) {
        return helix::kDefaultTheme;
    }
    return saved_theme;
}

std::string theme_to_remember(const std::string& current, const std::string& saved) {
    return is_lcars_theme(current) ? saved : current;
}

LcarsThemeSync& LcarsThemeSync::instance() {
    static LcarsThemeSync sync;
    return sync;
}

void LcarsThemeSync::attach() {
    auto& dsm = DisplaySettingsManager::instance();
    style_observer_ = helix::ui::observe<int>(
        dsm.subject_lcars_style(), this,
        [](LcarsThemeSync* self, int v) { self->apply_style(static_cast<LcarsStyle>(v)); },
        dsm.get_subjects_lifetime());
}

void LcarsThemeSync::detach() {
    style_observer_.reset();
}

void LcarsThemeSync::apply_style(LcarsStyle style) {
    auto& dsm = DisplaySettingsManager::instance();
    Config* config = Config::get_instance();
    if (config->get<int>(kAppliedStyleKey, -1) == static_cast<int>(style)) {
        return;
    }
    const std::string current = dsm.get_theme_name();
    const std::string saved = config->get<std::string>(kPrevThemeKey, "");

    std::string target;
    if (style == LcarsStyle::Off) {
        target = theme_for_style(style, saved.empty() ? current : saved);
        config->set<std::string>(kPrevThemeKey, "");
    } else {
        config->set<std::string>(kPrevThemeKey, theme_to_remember(current, saved));
        target = theme_for_style(style, saved);
    }
    config->set<int>(kAppliedStyleKey, static_cast<int>(style));

    if (target == current) {
        return;
    }
    helix::ThemeData theme = helix::load_theme_from_file(target);
    if (!theme.is_valid()) {
        spdlog::warn("[LCARS] Theme '{}' not found; keeping '{}'", target, current);
        return;
    }
    spdlog::info("[LCARS] Style {} -> theme '{}'", static_cast<int>(style), target);
    dsm.set_theme_name(target);
    theme_manager_preview(theme);
}

} // namespace helix::lcars
