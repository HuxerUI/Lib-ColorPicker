#pragma once

/// @file
/// @brief Composable atomic color-picking views: ColorArea, HueSlider, AlphaSlider, ColorChannelSlider,
/// ColorSwatch, ColorSwatches, PresetPalettes, and ColorInput.
///
/// Include <huxerui/colorpicker.h> or <huxerui/colorpicker/components.h> and link HuxerUI::ColorPicker.
/// Every component is strictly controlled: user interaction proposes changes via ColorPickerEvents or
/// ColorChannelEvents without mutating application-owned values directly.

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <huxerui/color.h>
#include <huxerui/colorpicker/color_space.h>
#include <huxerui/colorpicker/events.h>
#include <huxerui/colorpicker/style.h>
#include <huxerui/layout.h>
#include <huxerui/resource.h>
#include <huxerui/state.h>
#include <huxerui/view.h>

namespace huxerui::colorpicker {

namespace detail {
struct AreaConfig;
struct HueSliderConfig;
struct AlphaSliderConfig;
struct ChannelSliderConfig;
struct SwatchConfig;
struct SwatchesConfig;
struct InputConfig;
} // namespace detail

/// @brief Selects an individual color channel controlled by ColorChannelSlider.
enum class ColorChannel : std::uint8_t {
  /// Red channel in sRGB `[0, 1]`.
  Red,
  /// Green channel in sRGB `[0, 1]`.
  Green,
  /// Blue channel in sRGB `[0, 1]`.
  Blue,
  /// Straight alpha channel `[0, 1]`.
  Alpha,
  /// HSV/HSL hue angle in `[0, 360)`.
  Hue,
  /// HSV saturation in `[0, 1]`.
  HsvSaturation,
  /// HSV value (brightness) in `[0, 1]`.
  HsvValue,
  /// HSL saturation in `[0, 1]`.
  HslSaturation,
  /// HSL lightness in `[0, 1]`.
  HslLightness,
  /// OKLCH perceptual lightness in `[0, 1]`.
  OklchLightness,
  /// OKLCH chroma in `[0, 0.4]`, gamut-mapped on output.
  OklchChroma,
  /// OKLCH hue angle in `[0, 360)`.
  OklchHue,
};

/// @brief Describes one selectable entry in ColorSwatches.
struct SwatchItem {
  /// Color represented by the swatch.
  Color color;
  /// Accessible name and display label; when empty, the formatted hexadecimal value is announced.
  StringVariant label{};

  bool operator==(const SwatchItem&) const = default;
};

/// @brief Built-in read-only color palette collections suitable for ColorSwatches and ColorPicker.
struct PresetPalettes {
  /// @brief Returns a balanced 16-color general-purpose palette covering primary, accent, and neutral tones.
  /// @return Vector of labeled SwatchItem entries.
  static std::vector<SwatchItem> Basic();

  /// @brief Returns an 18-color Material-inspired palette with crisp chromatic steps.
  /// @return Vector of labeled SwatchItem entries.
  static std::vector<SwatchItem> Material();

  /// @brief Returns a 16-color soft pastel palette suitable for highlights, tags, and annotations.
  /// @return Vector of labeled SwatchItem entries.
  static std::vector<SwatchItem> Pastel();

  /// @brief Returns a 10-step neutral grayscale ramp from black to white.
  /// @return Vector of labeled SwatchItem entries.
  static std::vector<SwatchItem> Grayscale();
};

/// @brief Interactive 2D color plane supporting HSV (S x V), HSL (S x L), and OKLCH (C x L) models.
///
/// Supports pointer drag capture, keyboard arrow nudging (`Shift` for 10% coarse steps, `Alt`/`Ctrl` for 0.2%
/// fine steps, `Home`/`End` for extremes), and semantic range announcements. Supply Hue() when composing
/// alongside a standalone HueSlider so hue does not collapse to zero at black, white, or gray.
/// @code{.cpp}
/// auto color = UseState(Color::Rgb(31, 111, 235));
/// auto hue = UseState(ToHsv(color.Get()).h);
/// return Column {
///     ColorArea(color)
///         .Hue(hue)
///         .OnChanged([color](Color next) mutable { color = next; }),
///     HueSlider(hue)
///         .OnChanged([color, hue](float h) mutable {
///           hue = h;
///           auto hsv = ToHsv(color.Get(), h);
///           hsv.h = h;
///           color = FromHsv(hsv);
///         }),
/// }.With(Spacing(8.0F));
/// @endcode
class ColorArea final : public huxerui::detail::TypedView<ColorArea> {
public:
  /// @brief Constructs a ColorArea displaying the supplied controlled color.
  /// @param value Current controlled sRGB color.
  explicit ColorArea(Color value);

  /// @brief Constructs a ColorArea reading its controlled color from a HuxerUI State handle.
  /// @param value Observable Color State handle.
  explicit ColorArea(const State<Color>& value) : ColorArea(value.Get()) {}

  /// @brief Selects the 2D color plane model (HSV, HSL, or OKLCH).
  /// @param model Color-space plane used for painting and pointer/keyboard mapping.
  /// @return Updated ColorArea declaration for fluent chaining.
  ColorArea Model(ColorSpaceModel model) &&;

  /// @brief Supplies an explicit hue angle in degrees to preserve across achromatic coordinates.
  /// @param hue_degrees Hue angle in degrees; normalized to `[0, 360)`.
  /// @return Updated ColorArea declaration for fluent chaining.
  ColorArea Hue(float hue_degrees) &&;

  /// @brief Reads the explicit hue angle from a HuxerUI State handle.
  /// @param hue_degrees Observable hue State handle in degrees.
  /// @return Updated ColorArea declaration for fluent chaining.
  ColorArea Hue(const State<float>& hue_degrees) && {
    return std::move(*this).Hue(hue_degrees.Get());
  }

  /// @brief Controls whether the sRGB gamut boundary curve is drawn when Model() is ColorSpaceModel::Oklch.
  /// @param show True to draw the gamut boundary indicator, false to hide it.
  /// @return Updated ColorArea declaration for fluent chaining.
  ColorArea ShowGamutBoundary(bool show = true) &&;

  /// @brief Overrides the inherited Environment ColorPickerStyle for this ColorArea.
  /// @param style Explicit visual style tokens.
  /// @return Updated ColorArea declaration for fluent chaining.
  ColorArea Style(ColorPickerStyle style) &&;

  /// @brief Sets the accessible label published to assistive technology.
  /// @param accessible_label Literal or localized label describing the color plane.
  /// @return Updated ColorArea declaration for fluent chaining.
  ColorArea Label(StringVariant accessible_label) &&;

  /// @brief Handles ColorPickerEvents::Started when a pointer drag or keyboard edit begins.
  /// @param function Callback compatible with `void(Color)`.
  /// @return Updated ColorArea declaration for fluent chaining.
  template <class Function> ColorArea OnStarted(Function&& function) && {
    return std::move(*this).template On<ColorPickerEvents::Started>(std::forward<Function>(function));
  }

  /// @brief Handles ColorPickerEvents::Changed for live candidate colors during interaction.
  /// @param function Callback compatible with `void(Color)`.
  /// @return Updated ColorArea declaration for fluent chaining.
  template <class Function> ColorArea OnChanged(Function&& function) && {
    return std::move(*this).template On<ColorPickerEvents::Changed>(std::forward<Function>(function));
  }

  /// @brief Handles ColorPickerEvents::Committed for final color proposals.
  /// @param function Callback compatible with `void(Color)`.
  /// @return Updated ColorArea declaration for fluent chaining.
  template <class Function> ColorArea OnCommitted(Function&& function) && {
    return std::move(*this).template On<ColorPickerEvents::Committed>(std::forward<Function>(function));
  }

  /// @brief Handles ColorPickerEvents::Canceled when an active pointer drag is canceled.
  /// @param function Callback compatible with `void()`.
  /// @return Updated ColorArea declaration for fluent chaining.
  template <class Function> ColorArea OnCanceled(Function&& function) && {
    return std::move(*this).template On<ColorPickerEvents::Canceled>(std::forward<Function>(function));
  }

private:
  explicit ColorArea(std::shared_ptr<detail::AreaConfig> config);

  std::shared_ptr<detail::AreaConfig> config_;
};

/// @brief Interactive 1D hue track covering `[0, 360)` degrees in sRGB or OKLCH spectrum order.
///
/// Supports horizontal and vertical layouts, pointer drag capture, keyboard arrow nudging (`1` degree default,
/// `15` degrees with `Shift`, `Home`/`End` for `0`/`360`), and `SemanticRole::Slider` actions.
class HueSlider final : public huxerui::detail::TypedView<HueSlider> {
public:
  /// @brief Constructs a HueSlider at the supplied controlled hue angle in degrees.
  /// @param hue_degrees Hue angle in degrees; normalized into `[0, 360)`.
  explicit HueSlider(float hue_degrees);

  /// @brief Constructs a HueSlider reading its hue angle from a HuxerUI State handle.
  /// @param hue_degrees Observable hue State handle in degrees.
  explicit HueSlider(const State<float>& hue_degrees) : HueSlider(hue_degrees.Get()) {}

  /// @brief Selects horizontal or vertical track orientation.
  /// @param axis Axis::Horizontal (default) or Axis::Vertical.
  /// @return Updated HueSlider declaration for fluent chaining.
  HueSlider Orientation(Axis axis) &&;

  /// @brief Selects whether the track paints an sRGB rainbow spectrum or a perceptually uniform OKLCH hue strip.
  /// @param model ColorSpaceModel::Oklch selects the OKLCH hue ramp; Hsv and Hsl paint the standard sRGB spectrum.
  /// @return Updated HueSlider declaration for fluent chaining.
  HueSlider Spectrum(ColorSpaceModel model) &&;

  /// @brief Overrides the inherited Environment ColorPickerStyle for this HueSlider.
  /// @param style Explicit visual style tokens.
  /// @return Updated HueSlider declaration for fluent chaining.
  HueSlider Style(ColorPickerStyle style) &&;

  /// @brief Sets the accessible label published to assistive technology.
  /// @param accessible_label Literal or localized slider name.
  /// @return Updated HueSlider declaration for fluent chaining.
  HueSlider Label(StringVariant accessible_label) &&;

  /// @brief Handles ColorChannelEvents::Started when an adjustment begins.
  /// @param function Callback compatible with `void(float)`.
  /// @return Updated HueSlider declaration for fluent chaining.
  template <class Function> HueSlider OnStarted(Function&& function) && {
    return std::move(*this).template On<ColorChannelEvents::Started>(std::forward<Function>(function));
  }

  /// @brief Handles ColorChannelEvents::Changed for live hue proposals in `[0, 360)`.
  /// @param function Callback compatible with `void(float)`.
  /// @return Updated HueSlider declaration for fluent chaining.
  template <class Function> HueSlider OnChanged(Function&& function) && {
    return std::move(*this).template On<ColorChannelEvents::Changed>(std::forward<Function>(function));
  }

  /// @brief Handles ColorChannelEvents::Committed for final hue proposals.
  /// @param function Callback compatible with `void(float)`.
  /// @return Updated HueSlider declaration for fluent chaining.
  template <class Function> HueSlider OnCommitted(Function&& function) && {
    return std::move(*this).template On<ColorChannelEvents::Committed>(std::forward<Function>(function));
  }

  /// @brief Handles ColorChannelEvents::Canceled when a pointer drag is canceled.
  /// @param function Callback compatible with `void()`.
  /// @return Updated HueSlider declaration for fluent chaining.
  template <class Function> HueSlider OnCanceled(Function&& function) && {
    return std::move(*this).template On<ColorChannelEvents::Canceled>(std::forward<Function>(function));
  }

private:
  explicit HueSlider(std::shared_ptr<detail::HueSliderConfig> config);

  std::shared_ptr<detail::HueSliderConfig> config_;
};

/// @brief Interactive opacity slider rendering a transparency checkerboard beneath a gradient to the base color.
///
/// Emits complete Color values with updated alpha through ColorPickerEvents while keeping RGB channels unchanged.
class AlphaSlider final : public huxerui::detail::TypedView<AlphaSlider> {
public:
  /// @brief Constructs an AlphaSlider displaying and adjusting the alpha channel of color.
  /// @param color Current controlled sRGB color.
  explicit AlphaSlider(Color color);

  /// @brief Constructs an AlphaSlider reading its controlled color from a HuxerUI State handle.
  /// @param color Observable Color State handle.
  explicit AlphaSlider(const State<Color>& color) : AlphaSlider(color.Get()) {}

  /// @brief Selects horizontal or vertical track orientation.
  /// @param axis Axis::Horizontal (default) or Axis::Vertical.
  /// @return Updated AlphaSlider declaration for fluent chaining.
  AlphaSlider Orientation(Axis axis) &&;

  /// @brief Overrides the inherited Environment ColorPickerStyle for this AlphaSlider.
  /// @param style Explicit visual style tokens.
  /// @return Updated AlphaSlider declaration for fluent chaining.
  AlphaSlider Style(ColorPickerStyle style) &&;

  /// @brief Sets the accessible label published to assistive technology.
  /// @param accessible_label Literal or localized slider name.
  /// @return Updated AlphaSlider declaration for fluent chaining.
  AlphaSlider Label(StringVariant accessible_label) &&;

  /// @brief Handles ColorPickerEvents::Started when an adjustment begins.
  /// @param function Callback compatible with `void(Color)`.
  /// @return Updated AlphaSlider declaration for fluent chaining.
  template <class Function> AlphaSlider OnStarted(Function&& function) && {
    return std::move(*this).template On<ColorPickerEvents::Started>(std::forward<Function>(function));
  }

  /// @brief Handles ColorPickerEvents::Changed for live candidate colors with updated alpha.
  /// @param function Callback compatible with `void(Color)`.
  /// @return Updated AlphaSlider declaration for fluent chaining.
  template <class Function> AlphaSlider OnChanged(Function&& function) && {
    return std::move(*this).template On<ColorPickerEvents::Changed>(std::forward<Function>(function));
  }

  /// @brief Handles ColorPickerEvents::Committed for final color proposals.
  /// @param function Callback compatible with `void(Color)`.
  /// @return Updated AlphaSlider declaration for fluent chaining.
  template <class Function> AlphaSlider OnCommitted(Function&& function) && {
    return std::move(*this).template On<ColorPickerEvents::Committed>(std::forward<Function>(function));
  }

  /// @brief Handles ColorPickerEvents::Canceled when a pointer drag is canceled.
  /// @param function Callback compatible with `void()`.
  /// @return Updated AlphaSlider declaration for fluent chaining.
  template <class Function> AlphaSlider OnCanceled(Function&& function) && {
    return std::move(*this).template On<ColorPickerEvents::Canceled>(std::forward<Function>(function));
  }

private:
  explicit AlphaSlider(std::shared_ptr<detail::AlphaSliderConfig> config);

  std::shared_ptr<detail::AlphaSliderConfig> config_;
};

/// @brief Interactive single-channel slider for arbitrary RGB, HSV, HSL, or OKLCH channels.
///
/// Dynamically paints a live preview gradient showing the resulting color across the selected channel's domain
/// while holding the remaining channels fixed.
class ColorChannelSlider final : public huxerui::detail::TypedView<ColorChannelSlider> {
public:
  /// @brief Constructs a slider controlling one channel of color.
  /// @param color Current controlled sRGB color.
  /// @param channel Color channel adjusted by this slider.
  ColorChannelSlider(Color color, ColorChannel channel);

  /// @brief Constructs a slider reading its controlled color from a HuxerUI State handle.
  /// @param color Observable Color State handle.
  /// @param channel Color channel adjusted by this slider.
  ColorChannelSlider(const State<Color>& color, ColorChannel channel)
      : ColorChannelSlider(color.Get(), channel) {}

  /// @brief Selects horizontal or vertical track orientation.
  /// @param axis Axis::Horizontal (default) or Axis::Vertical.
  /// @return Updated ColorChannelSlider declaration for fluent chaining.
  ColorChannelSlider Orientation(Axis axis) &&;

  /// @brief Supplies a fallback hue angle in degrees preserved when converting achromatic colors for polar channels.
  /// @param hue_degrees Hue angle in degrees; normalized to `[0, 360)`.
  /// @return Updated ColorChannelSlider declaration for fluent chaining.
  ColorChannelSlider PreserveHue(float hue_degrees) &&;

  /// @brief Overrides the inherited Environment ColorPickerStyle for this slider.
  /// @param style Explicit visual style tokens.
  /// @return Updated ColorChannelSlider declaration for fluent chaining.
  ColorChannelSlider Style(ColorPickerStyle style) &&;

  /// @brief Sets the accessible label published to assistive technology.
  /// @param accessible_label Literal or localized slider name.
  /// @return Updated ColorChannelSlider declaration for fluent chaining.
  ColorChannelSlider Label(StringVariant accessible_label) &&;

  /// @brief Handles ColorPickerEvents::Started when an adjustment begins.
  /// @param function Callback compatible with `void(Color)`.
  /// @return Updated ColorChannelSlider declaration for fluent chaining.
  template <class Function> ColorChannelSlider OnStarted(Function&& function) && {
    return std::move(*this).template On<ColorPickerEvents::Started>(std::forward<Function>(function));
  }

  /// @brief Handles ColorPickerEvents::Changed for live color proposals.
  /// @param function Callback compatible with `void(Color)`.
  /// @return Updated ColorChannelSlider declaration for fluent chaining.
  template <class Function> ColorChannelSlider OnChanged(Function&& function) && {
    return std::move(*this).template On<ColorPickerEvents::Changed>(std::forward<Function>(function));
  }

  /// @brief Handles ColorPickerEvents::Committed for final color proposals.
  /// @param function Callback compatible with `void(Color)`.
  /// @return Updated ColorChannelSlider declaration for fluent chaining.
  template <class Function> ColorChannelSlider OnCommitted(Function&& function) && {
    return std::move(*this).template On<ColorPickerEvents::Committed>(std::forward<Function>(function));
  }

  /// @brief Handles ColorPickerEvents::Canceled when a pointer drag is canceled.
  /// @param function Callback compatible with `void()`.
  /// @return Updated ColorChannelSlider declaration for fluent chaining.
  template <class Function> ColorChannelSlider OnCanceled(Function&& function) && {
    return std::move(*this).template On<ColorPickerEvents::Canceled>(std::forward<Function>(function));
  }

private:
  explicit ColorChannelSlider(std::shared_ptr<detail::ChannelSliderConfig> config);

  std::shared_ptr<detail::ChannelSliderConfig> config_;
};

/// @brief Displays a single color preview chip over a transparency checkerboard, with optional old/new split comparison.
///
/// Attach View::OnClick() directly to use ColorSwatch as a trigger button for a HuxerUI PopupHandle or Dialog.
/// @code{.cpp}
/// ColorSwatch(accent)
///     .Size(28.0F)
///     .Label("Accent color")
///     .OnClick([&popup] { popup.Show(...); });
/// @endcode
class ColorSwatch final : public huxerui::detail::TypedView<ColorSwatch> {
public:
  /// @brief Constructs a ColorSwatch displaying color.
  /// @param color Color painted in the swatch.
  explicit ColorSwatch(Color color);

  /// @brief Constructs a ColorSwatch reading its color from a HuxerUI State handle.
  /// @param color Observable Color State handle.
  explicit ColorSwatch(const State<Color>& color) : ColorSwatch(color.Get()) {}

  /// @brief Displays a split comparison swatch with previous on the left half and the current color on the right half.
  /// @param previous Optional reference color; pass `std::nullopt` to show a single uniform swatch.
  /// @return Updated ColorSwatch declaration for fluent chaining.
  ColorSwatch ReferenceColor(std::optional<Color> previous) &&;

  /// @brief Marks the swatch with a themed selection ring and high-contrast checkmark indicator.
  /// @param selected True to show the selected treatment, false otherwise.
  /// @return Updated ColorSwatch declaration for fluent chaining.
  ColorSwatch Selected(bool selected = true) &&;

  /// @brief Overrides the square swatch extent in logical DIPs.
  /// @param size Finite positive side length or diameter in DIPs.
  /// @return Updated ColorSwatch declaration for fluent chaining.
  /// @throws std::invalid_argument If size is non-finite or not strictly positive.
  ColorSwatch Size(float size) &&;

  /// @brief Renders the swatch as a circle when true, or a rounded square when false.
  /// @param circle True for circular geometry, false for rounded square geometry.
  /// @return Updated ColorSwatch declaration for fluent chaining.
  ColorSwatch Circle(bool circle = true) &&;

  /// @brief Overrides the inherited Environment ColorPickerStyle for this ColorSwatch.
  /// @param style Explicit visual style tokens.
  /// @return Updated ColorSwatch declaration for fluent chaining.
  ColorSwatch Style(ColorPickerStyle style) &&;

  /// @brief Sets the accessible label published to assistive technology.
  /// @param accessible_label Literal or localized swatch description.
  /// @return Updated ColorSwatch declaration for fluent chaining.
  ColorSwatch Label(StringVariant accessible_label) &&;

private:
  explicit ColorSwatch(std::shared_ptr<detail::SwatchConfig> config);

  std::shared_ptr<detail::SwatchConfig> config_;
};

/// @brief Interactive palette grid supporting keyboard arrow navigation, selection highlights, and custom swatches.
///
/// Implements roving keyboard focus across grid cells (`Left`/`Right`/`Up`/`Down`, `Home`/`End`, `Enter`/`Space`)
/// and publishes `SemanticRole::Grid` with virtual cell metadata.
class ColorSwatches final : public huxerui::detail::TypedView<ColorSwatches> {
public:
  /// @brief Constructs a ColorSwatches grid from labeled SwatchItem entries.
  /// @param items Ordered palette entries to render.
  explicit ColorSwatches(std::vector<SwatchItem> items);

  /// @brief Constructs a ColorSwatches grid from unlabeled Color values (formatted as hexadecimal for accessibility).
  /// @param colors Ordered span of colors copied into swatch items.
  explicit ColorSwatches(std::span<const Color> colors);

  /// @brief Highlights swatches matching the controlled selected color within 8-bit channel tolerance.
  /// @param color Optional selected color, or `std::nullopt` for no selection highlight.
  /// @return Updated ColorSwatches declaration for fluent chaining.
  ColorSwatches Selected(std::optional<Color> color) &&;

  /// @brief Sets a fixed column count, or passes `0` to wrap automatically to available width.
  /// @param count Number of columns per row, or `0` for automatic wrapping.
  /// @return Updated ColorSwatches declaration for fluent chaining.
  ColorSwatches Columns(std::size_t count) &&;

  /// @brief Overrides the individual swatch extent in DIPs.
  /// @param size Finite positive swatch size in DIPs.
  /// @return Updated ColorSwatches declaration for fluent chaining.
  /// @throws std::invalid_argument If size is non-finite or not strictly positive.
  ColorSwatches SwatchSize(float size) &&;

  /// @brief Renders swatch cells as circles when true, or rounded squares when false.
  /// @param circle True for circular swatches, false for rounded squares.
  /// @return Updated ColorSwatches declaration for fluent chaining.
  ColorSwatches Circle(bool circle = true) &&;

  /// @brief Overrides the inherited Environment ColorPickerStyle for this palette grid.
  /// @param style Explicit visual style tokens.
  /// @return Updated ColorSwatches declaration for fluent chaining.
  ColorSwatches Style(ColorPickerStyle style) &&;

  /// @brief Sets the accessible label published for the swatch grid.
  /// @param accessible_label Literal or localized palette description.
  /// @return Updated ColorSwatches declaration for fluent chaining.
  ColorSwatches Label(StringVariant accessible_label) &&;

  /// @brief Handles ColorPickerEvents::Changed when a swatch is chosen.
  /// @param function Callback compatible with `void(Color)`.
  /// @return Updated ColorSwatches declaration for fluent chaining.
  template <class Function> ColorSwatches OnChanged(Function&& function) && {
    return std::move(*this).template On<ColorPickerEvents::Changed>(std::forward<Function>(function));
  }

  /// @brief Handles ColorPickerEvents::Committed when a swatch is chosen.
  /// @param function Callback compatible with `void(Color)`.
  /// @return Updated ColorSwatches declaration for fluent chaining.
  template <class Function> ColorSwatches OnCommitted(Function&& function) && {
    return std::move(*this).template On<ColorPickerEvents::Committed>(std::forward<Function>(function));
  }

private:
  explicit ColorSwatches(std::shared_ptr<detail::SwatchesConfig> config);

  std::shared_ptr<detail::SwatchesConfig> config_;
};

/// @brief Multi-format textual color editor with format cycling, validation feedback, and Escape revert.
///
/// Accepts HEX, `rgb()`/`rgba()`, `hsl()`/`hsla()`, and `oklch()` strings regardless of the currently displayed
/// format. Pressing Enter or moving focus away commits valid edits; invalid text displays a validation error
/// without mutating the controlled value; pressing Escape reverts the draft text and emits ColorPickerEvents::Canceled.
class ColorInput final : public huxerui::detail::TypedView<ColorInput> {
public:
  /// @brief Constructs a ColorInput bound to a controlled color value.
  /// @param value Current controlled sRGB color.
  explicit ColorInput(Color value);

  /// @brief Constructs a ColorInput reading its controlled color from a HuxerUI State handle.
  /// @param value Observable Color State handle.
  explicit ColorInput(const State<Color>& value) : ColorInput(value.Get()) {}

  /// @brief Controls the active display format explicitly; omit to let ColorInput manage format cycling internally.
  /// @param format Active textual representation.
  /// @return Updated ColorInput declaration for fluent chaining.
  ColorInput Format(ColorFormat format) &&;

  /// @brief Restricts the formats offered by the format selector button.
  /// @param formats Non-empty ordered list of selectable ColorFormat entries.
  /// @return Updated ColorInput declaration for fluent chaining.
  /// @throws std::invalid_argument If formats is empty.
  ColorInput AvailableFormats(std::vector<ColorFormat> formats) &&;

  /// @brief Controls whether the alpha channel is displayed and editable in formatted output.
  /// @param show True to display and accept alpha, false to keep colors opaque.
  /// @return Updated ColorInput declaration for fluent chaining.
  ColorInput ShowAlpha(bool show = true) &&;

  /// @brief Overrides the inherited Environment ColorPickerStyle for this ColorInput.
  /// @param style Explicit visual style tokens.
  /// @return Updated ColorInput declaration for fluent chaining.
  ColorInput Style(ColorPickerStyle style) &&;

  /// @brief Sets the accessible label published for the color input field.
  /// @param accessible_label Literal or localized input description.
  /// @return Updated ColorInput declaration for fluent chaining.
  ColorInput Label(StringVariant accessible_label) &&;

  /// @brief Handles ColorPickerEvents::Changed when valid input produces a candidate color.
  /// @param function Callback compatible with `void(Color)`.
  /// @return Updated ColorInput declaration for fluent chaining.
  template <class Function> ColorInput OnChanged(Function&& function) && {
    return std::move(*this).template On<ColorPickerEvents::Changed>(std::forward<Function>(function));
  }

  /// @brief Handles ColorPickerEvents::Committed when a valid color string is submitted.
  /// @param function Callback compatible with `void(Color)`.
  /// @return Updated ColorInput declaration for fluent chaining.
  template <class Function> ColorInput OnCommitted(Function&& function) && {
    return std::move(*this).template On<ColorPickerEvents::Committed>(std::forward<Function>(function));
  }

  /// @brief Handles ColorPickerEvents::Canceled when uncommitted edits are dismissed with Escape.
  /// @param function Callback compatible with `void()`.
  /// @return Updated ColorInput declaration for fluent chaining.
  template <class Function> ColorInput OnCanceled(Function&& function) && {
    return std::move(*this).template On<ColorPickerEvents::Canceled>(std::forward<Function>(function));
  }

  /// @brief Handles ColorPickerEvents::FormatChanged when the user switches the displayed color format.
  /// @param function Callback compatible with `void(ColorFormat)`.
  /// @return Updated ColorInput declaration for fluent chaining.
  template <class Function> ColorInput OnFormatChanged(Function&& function) && {
    return std::move(*this).template On<ColorPickerEvents::FormatChanged>(std::forward<Function>(function));
  }

private:
  explicit ColorInput(std::shared_ptr<detail::InputConfig> config);

  std::shared_ptr<detail::InputConfig> config_;
};

} // namespace huxerui::colorpicker
