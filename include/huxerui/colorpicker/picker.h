#pragma once

/// @file
/// @brief Composite controlled ColorPicker view combining ColorArea, HueSlider, AlphaSlider, ColorSwatch preview,
/// ColorInput, ColorSwatches, and an optional eyedropper hook.

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <huxerui/color.h>
#include <huxerui/colorpicker/color_space.h>
#include <huxerui/colorpicker/components.h>
#include <huxerui/colorpicker/events.h>
#include <huxerui/colorpicker/style.h>
#include <huxerui/resource.h>
#include <huxerui/state.h>
#include <huxerui/view.h>

namespace huxerui::colorpicker {

namespace detail {
struct PickerConfig;
} // namespace detail

/// @brief Selects density and section proportions for the composite ColorPicker panel.
enum class ColorPickerLayout : std::uint8_t {
  /// Full-size panel suitable for popovers, dialogs, and dedicated color-editing panes.
  Standard,
  /// Reduced height and spacing tailored for compact inspectors and embedded tool panels.
  Compact,
};

/// @brief Composite, strictly controlled color picker panel for HuxerUI.
///
/// Combines a 2D ColorArea (HSV, HSL, or OKLCH), HueSlider, optional AlphaSlider, optional ColorSwatch preview
/// (with optional old/new comparison reset), optional ColorInput, optional ColorSwatches palette, and an opt-in
/// eyedropper trigger hook. Internally preserves polar hue coordinates across achromatic black/white/gray values
/// while external edits to the controlled Color resynchronize automatically.
/// @code{.cpp}
/// [[huxerui::composable]]
/// huxerui::View AccentSettings() {
///   auto color = huxerui::UseState(huxerui::Color::Rgb(31, 111, 235));
///   return huxerui::colorpicker::ColorPicker(color)
///       .ColorSpace(huxerui::colorpicker::ColorSpaceModel::Oklch)
///       .ShowAlpha(true)
///       .Swatches(huxerui::colorpicker::PresetPalettes::Basic())
///       .OnChanged([color](huxerui::Color next) mutable { color = next; });
/// }
/// @endcode
class ColorPicker final : public huxerui::detail::TypedView<ColorPicker> {
public:
  /// @brief Constructs a ColorPicker displaying the supplied controlled color.
  /// @param value Current controlled sRGB color.
  explicit ColorPicker(Color value);

  /// @brief Constructs a ColorPicker reading its controlled color from a HuxerUI State handle.
  /// @param value Observable Color State handle.
  explicit ColorPicker(const State<Color>& value) : ColorPicker(value.Get()) {}

  /// @brief Selects the 2D color model used by the embedded ColorArea and HueSlider.
  /// @param model ColorSpaceModel::Hsv (default), ColorSpaceModel::Hsl, or ColorSpaceModel::Oklch.
  /// @return Updated ColorPicker declaration for fluent chaining.
  ColorPicker ColorSpace(ColorSpaceModel model) &&;

  /// @brief Selects standard or compact vertical density.
  /// @param layout Layout density preset.
  /// @return Updated ColorPicker declaration for fluent chaining.
  ColorPicker Layout(ColorPickerLayout layout) &&;

  /// @brief Controls whether the AlphaSlider and alpha text editing are enabled.
  /// @param show True to enable alpha editing (default), false to restrict edits to opaque colors.
  /// @return Updated ColorPicker declaration for fluent chaining.
  ColorPicker ShowAlpha(bool show = true) &&;

  /// @brief Controls whether the live color preview swatch is shown alongside the sliders.
  /// @param show True to display the preview swatch (default), false to hide it.
  /// @return Updated ColorPicker declaration for fluent chaining.
  ColorPicker ShowPreview(bool show = true) &&;

  /// @brief Supplies a reference color for side-by-side comparison; clicking the reference swatch proposes reverting to it.
  /// @param previous Optional reference color, or `std::nullopt` for a single solid preview swatch.
  /// @return Updated ColorPicker declaration for fluent chaining.
  ColorPicker ReferenceColor(std::optional<Color> previous) &&;

  /// @brief Controls whether the textual ColorInput bar is displayed.
  /// @param show True to show textual input and format switching (default), false to hide it.
  /// @return Updated ColorPicker declaration for fluent chaining.
  ColorPicker ShowInputs(bool show = true) &&;

  /// @brief Sets a controlled active text format for the embedded ColorInput.
  /// @param format Active textual representation.
  /// @return Updated ColorPicker declaration for fluent chaining.
  ColorPicker Format(ColorFormat format) &&;

  /// @brief Configures the ordered list of formats offered by the embedded ColorInput format selector.
  /// @param formats Non-empty ordered list of selectable ColorFormat values.
  /// @return Updated ColorPicker declaration for fluent chaining.
  /// @throws std::invalid_argument If formats is empty.
  ColorPicker AvailableFormats(std::vector<ColorFormat> formats) &&;

  /// @brief Supplies preset or recent swatches displayed below the input bar; pass an empty vector to hide swatches.
  /// @param items Ordered swatch entries.
  /// @return Updated ColorPicker declaration for fluent chaining.
  ColorPicker Swatches(std::vector<SwatchItem> items) &&;

  /// @brief Supplies unlabeled preset colors displayed below the input bar.
  /// @param colors Ordered span of colors copied into swatch items.
  /// @return Updated ColorPicker declaration for fluent chaining.
  ColorPicker Swatches(std::span<const Color> colors) &&;

  /// @brief Configures the number of swatch columns, or `0` for automatic width-based wrapping.
  /// @param columns Number of columns per row, or `0` for automatic wrapping.
  /// @return Updated ColorPicker declaration for fluent chaining.
  ColorPicker SwatchColumns(std::size_t columns) &&;

  /// @brief Controls visibility of the optional eyedropper trigger button.
  ///
  /// The button does not bind to platform screen capture directly; listen to OnEyedropperRequested() to invoke a
  /// host-provided or platform-specific eyedropper workflow.
  /// @param show True to display the eyedropper button, false to hide it (default).
  /// @return Updated ColorPicker declaration for fluent chaining.
  ColorPicker ShowEyedropper(bool show = true) &&;

  /// @brief Overrides the inherited Environment ColorPickerStyle for this ColorPicker.
  /// @param style Explicit visual style tokens.
  /// @return Updated ColorPicker declaration for fluent chaining.
  ColorPicker Style(ColorPickerStyle style) &&;

  /// @brief Sets the accessible label published for the composite picker region.
  /// @param accessible_label Literal or localized picker name.
  /// @return Updated ColorPicker declaration for fluent chaining.
  ColorPicker Label(StringVariant accessible_label) &&;

  /// @brief Handles ColorPickerEvents::Started when any child adjustment begins.
  /// @param function Callback compatible with `void(Color)`.
  /// @return Updated ColorPicker declaration for fluent chaining.
  template <class Function> ColorPicker OnStarted(Function&& function) && {
    return std::move(*this).template On<ColorPickerEvents::Started>(std::forward<Function>(function));
  }

  /// @brief Handles ColorPickerEvents::Changed for live candidate color proposals.
  /// @param function Callback compatible with `void(Color)`.
  /// @return Updated ColorPicker declaration for fluent chaining.
  template <class Function> ColorPicker OnChanged(Function&& function) && {
    return std::move(*this).template On<ColorPickerEvents::Changed>(std::forward<Function>(function));
  }

  /// @brief Handles ColorPickerEvents::Committed for final color proposals suitable for undo history.
  /// @param function Callback compatible with `void(Color)`.
  /// @return Updated ColorPicker declaration for fluent chaining.
  template <class Function> ColorPicker OnCommitted(Function&& function) && {
    return std::move(*this).template On<ColorPickerEvents::Committed>(std::forward<Function>(function));
  }

  /// @brief Handles ColorPickerEvents::Canceled when an active drag or uncommitted text edit is canceled.
  /// @param function Callback compatible with `void()`.
  /// @return Updated ColorPicker declaration for fluent chaining.
  template <class Function> ColorPicker OnCanceled(Function&& function) && {
    return std::move(*this).template On<ColorPickerEvents::Canceled>(std::forward<Function>(function));
  }

  /// @brief Handles ColorPickerEvents::FormatChanged when the user switches the active text format.
  /// @param function Callback compatible with `void(ColorFormat)`.
  /// @return Updated ColorPicker declaration for fluent chaining.
  template <class Function> ColorPicker OnFormatChanged(Function&& function) && {
    return std::move(*this).template On<ColorPickerEvents::FormatChanged>(std::forward<Function>(function));
  }

  /// @brief Handles ColorPickerEvents::EyedropperRequested and automatically shows the eyedropper button.
  /// @param function Callback compatible with `void()`.
  /// @return Updated ColorPicker declaration for fluent chaining.
  template <class Function> ColorPicker OnEyedropperRequested(Function&& function) && {
    EnableEyedropperButton();
    return std::move(*this).template On<ColorPickerEvents::EyedropperRequested>(std::forward<Function>(function));
  }

private:
  explicit ColorPicker(std::shared_ptr<detail::PickerConfig> config);
  void EnableEyedropperButton();

  std::shared_ptr<detail::PickerConfig> config_;
};

} // namespace huxerui::colorpicker
