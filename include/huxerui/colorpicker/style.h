#pragma once

/// @file
/// @brief Theme-aware visual tokens for HuxerUI::ColorPicker components.
///
/// ColorPickerStyle satisfies huxerui::EnvironmentValue, allowing applications to configure appearance globally
/// via ThemeDefinition::Set(), locally via ProvideEnvironment(), or per control via `.Style(...)`.

#include <optional>

#include <huxerui/color.h>
#include <huxerui/geometry.h>
#include <huxerui/indication.h>
#include <huxerui/layout.h>
#include <huxerui/paint.h>
#include <huxerui/text.h>
#include <huxerui/theme.h>

namespace huxerui::colorpicker {

/// @brief Visual geometry, surface, border, checkerboard, and typography tokens shared by ColorPicker views.
///
/// All dimensions use logical device-independent pixels (DIPs). When no explicit ColorPickerStyle is installed in
/// the active Environment or on a control, components derive their visual tokens from the active ThemeSpec via
/// FromTheme(), adapting automatically to HuxerTheme, HuxerDarkTheme, MaterialTheme, and MaterialDarkTheme.
/// @code{.cpp}
/// huxerui::ThemeDefinition theme = huxerui::HuxerDarkThemeDefinition();
/// auto style = huxerui::colorpicker::ColorPickerStyle::FromTheme(huxerui::HuxerDarkThemeSpec());
/// style.area_height = 192.0F;
/// theme.Set(style);
/// @endcode
struct ColorPickerStyle {
  /// Panel background fill for composite ColorPicker surfaces.
  VisualFill background = Color::White();
  /// Optional outer border drawn around composite ColorPicker surfaces.
  std::optional<Border> border = Border{Color::Rgb(87, 96, 106, 0.22F), 1.0F};
  /// Outer corner radii for composite ColorPicker panels.
  CornerRadii corner_radii{10.0F};
  /// Inner insets around composite ColorPicker sections.
  EdgeInsets padding = EdgeInsets::All(12.0F);
  /// Vertical spacing between major sections inside ColorPicker.
  float section_spacing = 10.0F;
  /// Spacing between sibling controls inside a section (sliders, preview, inputs).
  float control_spacing = 8.0F;

  /// Default height of a 2D ColorArea in DIPs.
  float area_height = 168.0F;
  /// Outer corner radius of a 2D ColorArea surface.
  float area_corner_radius = 6.0F;
  /// Hairline border drawn around a ColorArea surface.
  Color area_border = Color::Rgb(31, 35, 40, 0.14F);
  /// Outer radius of the 2D picker reticle thumb.
  float area_thumb_radius = 7.0F;
  /// Stroke width of the 2D picker reticle ring.
  float area_thumb_stroke_width = 2.0F;
  /// Stroke color of the sRGB gamut boundary curve shown in OKLCH ColorArea mode.
  Color gamut_boundary_color = Color::Rgb(255, 255, 255, 0.72F);

  /// Visual track thickness of HueSlider, AlphaSlider, and ColorChannelSlider (interactive hit area stays >= 24 DIP).
  float slider_thickness = 14.0F;
  /// Outer corner radius of color slider tracks.
  float slider_corner_radius = 7.0F;
  /// Outer radius of the movable thumb drawn on color sliders.
  float slider_thumb_radius = 8.0F;
  /// Hairline border drawn around color slider tracks.
  Color slider_border = Color::Rgb(31, 35, 40, 0.14F);

  /// Light tile color of the transparency checkerboard pattern.
  Color checker_light = Color::Rgb(255, 255, 255);
  /// Dark tile color of the transparency checkerboard pattern.
  Color checker_dark = Color::Rgb(222, 226, 230);
  /// Side length of one checkerboard square in DIPs.
  float checker_cell_size = 5.0F;

  /// Default side length of a swatch cell in ColorSwatches and ColorSwatch.
  float swatch_size = 24.0F;
  /// Corner radius of square swatch cells.
  float swatch_corner_radius = 5.0F;
  /// Spacing between adjacent cells in ColorSwatches.
  float swatch_spacing = 6.0F;
  /// Hairline border around each swatch cell.
  Color swatch_border = Color::Rgb(31, 35, 40, 0.16F);
  /// Highlight ring color drawn around a selected swatch.
  Color swatch_selected_ring = Color::Rgb(31, 111, 235);

  /// Typography and foreground color used for secondary field labels and channel tags.
  TextStyle label_style{Font::System(12.0F), Color::Rgb(87, 96, 106)};
  /// Typography and foreground color used for primary color readouts.
  TextStyle value_style{Font::System(13.0F), Color::Rgb(31, 35, 40)};
  /// Validation error accent color for invalid color strings.
  Color validation_error = Color::Rgb(207, 34, 46);
  /// Optional focus ring override; when absent, controls inherit ThemeSpec::interactions.focus_ring.
  std::optional<FocusRing> focus_ring{};

  /// @brief Returns the baseline light ColorPickerStyle before theme-specific derivation.
  /// @return Default light ColorPickerStyle snapshot.
  static ColorPickerStyle Default();

  /// @brief Derives a theme-adapted ColorPickerStyle from a HuxerUI ThemeSpec.
  /// @param theme Active light or dark ThemeSpec supplying palette, shape, spacing, and interaction tokens.
  /// @return Resolved ColorPickerStyle matching the supplied theme.
  static ColorPickerStyle FromTheme(const ThemeSpec& theme);

  bool operator==(const ColorPickerStyle&) const = default;
};

} // namespace huxerui::colorpicker
