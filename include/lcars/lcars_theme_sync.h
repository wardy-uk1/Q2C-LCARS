// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

/// Keeps the colour theme in step with the LCARS System setting: LCARS styles
/// pick their own theme, and Off gives back the theme the owner had before.

#include "core/observer_guard.h"
#include "lcars/lcars_format.h"

#include <string>

namespace helix::lcars {

/// "lcars-24th" / "lcars-25th" for the LCARS styles; for Off, @p saved_theme
/// unless it is empty or itself an LCARS theme, else the default theme.
std::string theme_for_style(LcarsStyle style, const std::string& saved_theme);

/// What to store as the theme to return to on Off: @p current unless it is an
/// LCARS theme, in which case the existing @p saved stays.
std::string theme_to_remember(const std::string& current, const std::string& saved);

/// "lcars_24th_century" / "lcars_25th_century" for the LCARS styles; for Off,
/// @p saved_sound unless it is empty or itself an LCARS sound set, else "default".
std::string sound_for_style(LcarsStyle style, const std::string& saved_sound);

/// True for a theme filename this fork ships for an LCARS style.
bool is_lcars_theme(const std::string& name);

class LcarsThemeSync {
  public:
    static LcarsThemeSync& instance();

    /// Observe `settings_lcars_style` and apply the matching theme on each change,
    /// live and persisted. Call once after DisplaySettingsManager::init_subjects().
    void attach();
    void detach();

    /// Apply @p style's theme, but only when it differs from the style last
    /// applied (`/display/lcars_applied_style`): a restart re-applying the same
    /// style leaves the owner's own theme pick alone. Off restores the theme
    /// remembered when LCARS turned on, then forgets it. The sound set follows
    /// the same rules (`/display/lcars_prev_sound`).
    void apply_style(LcarsStyle style);

  private:
    ObserverGuard style_observer_;
};

} // namespace helix::lcars
