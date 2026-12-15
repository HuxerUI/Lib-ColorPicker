#pragma once

/// @file
/// @brief sRGB, linear sRGB, HSV, HSL, Oklab, and OKLCH color models, gamut mapping, text parsing, formatting,
/// and WCAG contrast helpers.
///
/// Include <huxerui/colorpicker/color_space.h> and link HuxerUI::ColorPicker to use color-space math without
/// pulling in declarative UI views. All functions in this header are pure and safe to call off the UI thread.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include <huxerui/color.h>

namespace huxerui::colorpicker {

/// @brief Selects the 2D color model used by ColorArea and ColorPicker.
enum class ColorSpaceModel : std::uint8_t {
  /// Classic saturation (horizontal) by value/brightness (vertical) plane in HSV.
  Hsv,
  /// Saturation (horizontal) by lightness (vertical) plane in HSL.
  Hsl,
  /// Perceptually uniform chroma (horizontal) by lightness (vertical) plane in OKLCH with sRGB gamut mapping.
  Oklch,
};

/// @brief Selects the textual representation used for formatting and ColorInput editing.
enum class ColorFormat : std::uint8_t {
  /// Hexadecimal RGB or RGBA notation such as `#1F6FEB` or `#1F6FEBCC`.
  Hex,
  /// CSS-style `rgb(r, g, b)` or `rgba(r, g, b, a)` notation.
  Rgb,
  /// CSS-style `hsl(h, s%, l%)` or `hsla(h, s%, l%, a)` notation.
  Hsl,
  /// CSS Color 4 `oklch(L% C H)` or `oklch(L% C H / a)` notation.
  Oklch,
};

/// @brief Controls when the alpha channel is emitted by color formatting functions.
enum class AlphaDisplayMode : std::uint8_t {
  /// Emits alpha only when the color is not fully opaque.
  Auto,
  /// Always includes the alpha channel in the formatted string.
  Always,
  /// Omits the alpha channel even when the color is translucent.
  Never,
};

/// @brief Uncompanded linear-light sRGB color with straight alpha.
///
/// Channel values typically lie in `[0, 1]` for in-gamut sRGB colors and may briefly fall outside that range during
/// intermediate perceptual conversions before gamut mapping.
struct LinearSrgb {
  /// Linear red intensity.
  float r = 0.0F;
  /// Linear green intensity.
  float g = 0.0F;
  /// Linear blue intensity.
  float b = 0.0F;
  /// Straight alpha opacity in `[0, 1]`.
  float a = 1.0F;

  bool operator==(const LinearSrgb&) const = default;
};

/// @brief Cylindrical Hue-Saturation-Value representation in the sRGB gamut.
/// @code{.cpp}
/// const auto hsv = huxerui::colorpicker::ToHsv(huxerui::Color::Rgb(31, 111, 235));
/// const auto srgb = huxerui::colorpicker::FromHsv(hsv);
/// @endcode
struct HsvColor {
  /// Hue angle in degrees, normalized to `[0, 360)`.
  float h = 0.0F;
  /// Saturation in `[0, 1]`.
  float s = 0.0F;
  /// Value (brightness) in `[0, 1]`.
  float v = 0.0F;
  /// Straight alpha opacity in `[0, 1]`.
  float a = 1.0F;

  bool operator==(const HsvColor&) const = default;
};

/// @brief Cylindrical Hue-Saturation-Lightness representation in the sRGB gamut.
struct HslColor {
  /// Hue angle in degrees, normalized to `[0, 360)`.
  float h = 0.0F;
  /// Saturation in `[0, 1]`.
  float s = 0.0F;
  /// Lightness in `[0, 1]`.
  float l = 0.0F;
  /// Straight alpha opacity in `[0, 1]`.
  float a = 1.0F;

  bool operator==(const HslColor&) const = default;
};

/// @brief Perceptually uniform Cartesian Oklab color with straight alpha.
struct OklabColor {
  /// Perceptual lightness in `[0, 1]`.
  float l = 0.0F;
  /// Green-red chromatic opponent axis.
  float a = 0.0F;
  /// Blue-yellow chromatic opponent axis.
  float b = 0.0F;
  /// Straight alpha opacity in `[0, 1]`.
  float alpha = 1.0F;

  bool operator==(const OklabColor&) const = default;
};

/// @brief Perceptually uniform polar OKLCH color with straight alpha.
///
/// Colors with chroma exceeding the sRGB gamut boundary at a given `(l, h)` are gamut-mapped by FromOklch()
/// and ClampChromaToSrgb() while preserving lightness and hue.
/// @code{.cpp}
/// const huxerui::colorpicker::OklchColor accent{.l = 0.62F, .c = 0.21F, .h = 255.0F, .alpha = 1.0F};
/// const huxerui::Color srgb = huxerui::colorpicker::FromOklch(accent);
/// @endcode
struct OklchColor {
  /// Perceptual lightness in `[0, 1]`.
  float l = 0.0F;
  /// Non-negative chroma magnitude.
  float c = 0.0F;
  /// Hue angle in degrees, normalized to `[0, 360)`.
  float h = 0.0F;
  /// Straight alpha opacity in `[0, 1]`.
  float alpha = 1.0F;

  bool operator==(const OklchColor&) const = default;
};

/// @brief Formatting options accepted by FormatHex(), FormatRgb(), FormatHsl(), FormatOklch(), and FormatColor().
struct FormatOptions {
  /// Policy controlling whether the alpha component is emitted.
  AlphaDisplayMode alpha = AlphaDisplayMode::Auto;
  /// Uses uppercase hexadecimal digits (`#1F6FEB`) when true, or lowercase (`#1f6feb`) when false.
  bool uppercase_hex = true;
  /// Emits a leading `#` character for hexadecimal output when true.
  bool include_hash_prefix = true;

  bool operator==(const FormatOptions&) const = default;
};

/// @brief Structured outcome returned by ParseColor() when an input string is successfully decoded.
struct ColorParseResult {
  /// Clamped sRGB color parsed from the input string.
  Color color;
  /// Textual syntax family recognized by the parser.
  ColorFormat detected_format = ColorFormat::Hex;
  /// True when the input explicitly specified an alpha channel.
  bool has_alpha = false;

  bool operator==(const ColorParseResult&) const = default;
};

/// @brief Wraps an arbitrary finite hue angle into the half-open interval `[0, 360)`.
/// @param degrees Hue angle in degrees. Non-finite inputs return `0.0F`.
/// @return Equivalent hue angle in `[0, 360)`.
float NormalizeHue(float degrees) noexcept;

/// @brief Clamps all four channels of an sRGB Color to `[0, 1]`, replacing non-finite values with `0.0F` (`1.0F` for alpha).
/// @param color Input sRGB color.
/// @return Sanitized sRGB color with finite channels in `[0, 1]`.
Color ClampColor(Color color) noexcept;

/// @brief Converts a gamma-encoded sRGB Color into linear-light sRGB using the IEC 61966-2-1 transfer function.
/// @param srgb Input sRGB color.
/// @return Equivalent linear-light sRGB color with alpha preserved.
LinearSrgb ToLinearSrgb(Color srgb) noexcept;

/// @brief Encodes a linear-light sRGB color into gamma-encoded sRGB, clamping channels to `[0, 1]`.
/// @param linear Input linear-light sRGB color.
/// @return Gamma-encoded sRGB color with alpha preserved.
Color FromLinearSrgb(LinearSrgb linear) noexcept;

/// @brief Converts an sRGB Color to HSV.
/// @param srgb Input sRGB color.
/// @param preserve_hue Fallback hue angle in degrees used when saturation is zero (achromatic colors).
/// @return Equivalent HSV color with normalized hue in `[0, 360)`.
HsvColor ToHsv(Color srgb, float preserve_hue = 0.0F) noexcept;

/// @brief Converts an HSV color to sRGB.
/// @param hsv Input HSV color. Saturation, value, and alpha are clamped to `[0, 1]` and hue is wrapped to `[0, 360)`.
/// @return Equivalent sRGB color.
Color FromHsv(HsvColor hsv) noexcept;

/// @brief Converts an sRGB Color to HSL.
/// @param srgb Input sRGB color.
/// @param preserve_hue Fallback hue angle in degrees used when saturation is zero (achromatic colors).
/// @return Equivalent HSL color with normalized hue in `[0, 360)`.
HslColor ToHsl(Color srgb, float preserve_hue = 0.0F) noexcept;

/// @brief Converts an HSL color to sRGB.
/// @param hsl Input HSL color. Saturation, lightness, and alpha are clamped to `[0, 1]` and hue is wrapped to `[0, 360)`.
/// @return Equivalent sRGB color.
Color FromHsl(HslColor hsl) noexcept;

/// @brief Converts an sRGB Color to Cartesian Oklab.
/// @param srgb Input sRGB color.
/// @return Equivalent Oklab color with alpha preserved.
OklabColor ToOklab(Color srgb) noexcept;

/// @brief Converts an Oklab color to sRGB, clamping out-of-gamut linear channels to `[0, 1]`.
/// @param oklab Input Oklab color.
/// @return Equivalent gamma-encoded sRGB color.
Color FromOklab(OklabColor oklab) noexcept;

/// @brief Converts an sRGB Color to polar OKLCH.
/// @param srgb Input sRGB color.
/// @param preserve_hue Fallback hue angle in degrees used when chroma is near zero (achromatic colors).
/// @return Equivalent OKLCH color with normalized hue in `[0, 360)`.
OklchColor ToOklch(Color srgb, float preserve_hue = 0.0F) noexcept;

/// @brief Converts an OKLCH color to sRGB using lightness- and hue-preserving chroma gamut mapping.
/// @param oklch Input OKLCH color.
/// @return Gamut-mapped sRGB color with alpha preserved.
Color FromOklch(OklchColor oklch) noexcept;

/// @brief Reports whether an OKLCH color converts inside the `[0, 1]` linear sRGB cube without clipping.
/// @param oklch Input OKLCH color to test.
/// @param epsilon Tolerance applied to each linear sRGB boundary; must be non-negative.
/// @return True when every linear sRGB channel lies within `[-epsilon, 1 + epsilon]`.
bool IsInSrgbGamut(OklchColor oklch, float epsilon = 1e-4F) noexcept;

/// @brief Computes the largest OKLCH chroma at a given lightness and hue that remains inside the sRGB gamut.
/// @param lightness Perceptual lightness in `[0, 1]`. Values at or beyond `0` and `1` yield `0.0F`.
/// @param hue_degrees Hue angle in degrees.
/// @return Maximum in-gamut OKLCH chroma at `(lightness, hue_degrees)`.
float MaxSrgbChroma(float lightness, float hue_degrees) noexcept;

/// @brief Reduces chroma along constant lightness and hue until an OKLCH color lies within the sRGB gamut.
/// @param oklch Input OKLCH color.
/// @return In-gamut OKLCH color with identical lightness, normalized hue, and alpha.
OklchColor ClampChromaToSrgb(OklchColor oklch) noexcept;

/// @brief Formats an sRGB Color in hexadecimal notation (`#RRGGBB` or `#RRGGBBAA`).
/// @param color Input sRGB color.
/// @param options Controls alpha inclusion, digit case, and leading `#`.
/// @return Formatted hexadecimal string.
std::string FormatHex(Color color, FormatOptions options = {});

/// @brief Formats an sRGB Color in CSS `rgb(...)` or `rgba(...)` notation.
/// @param color Input sRGB color.
/// @param options Controls alpha inclusion.
/// @return Formatted RGB string.
std::string FormatRgb(Color color, FormatOptions options = {});

/// @brief Formats an sRGB Color in CSS `hsl(...)` or `hsla(...)` notation.
/// @param color Input sRGB color.
/// @param options Controls alpha inclusion.
/// @return Formatted HSL string.
std::string FormatHsl(Color color, FormatOptions options = {});

/// @brief Formats an sRGB Color in CSS Color 4 `oklch(...)` notation.
/// @param color Input sRGB color.
/// @param options Controls alpha inclusion.
/// @return Formatted OKLCH string.
std::string FormatOklch(Color color, FormatOptions options = {});

/// @brief Formats an sRGB Color using the selected ColorFormat.
/// @param color Input sRGB color.
/// @param format Output syntax family.
/// @param options Controls alpha inclusion and hexadecimal formatting details.
/// @return Formatted color string.
std::string FormatColor(Color color, ColorFormat format, FormatOptions options = {});

/// @brief Parses a 3-, 4-, 6-, or 8-digit hexadecimal color string, with or without a leading `#`.
/// @param text Input string; leading and trailing ASCII whitespace is ignored.
/// @return Parsed sRGB color, or `std::nullopt` if the input is not valid hexadecimal notation.
std::optional<Color> ParseHex(std::string_view text) noexcept;

/// @brief Parses a color string in HEX, `rgb()`/`rgba()`, `hsl()`/`hsla()`, or `oklch()` syntax.
///
/// Accepts leading/trailing whitespace, optional `#` for hexadecimal strings, comma- or space-separated CSS
/// arguments, percentage or numeric channels, and optional `/ alpha` slash syntax.
/// @param text Input color string to parse.
/// @return Decoded color, detected format, and alpha presence, or `std::nullopt` when invalid.
/// @code{.cpp}
/// if (auto parsed = huxerui::colorpicker::ParseColor("oklch(62% 0.19 255 / 0.8)")) {
///   ApplyAccent(parsed->color);
/// }
/// @endcode
std::optional<ColorParseResult> ParseColor(std::string_view text) noexcept;

/// @brief Computes WCAG 2.1 relative luminance for an sRGB Color, ignoring alpha.
/// @param color Input sRGB color.
/// @return Relative luminance in `[0, 1]`, where `0` is black and `1` is white.
float RelativeLuminance(Color color) noexcept;

/// @brief Computes the WCAG 2.1 contrast ratio between two opaque colors (or after compositing foreground over background).
/// @param foreground Foreground color; if translucent, it is alpha-composited over background first.
/// @param background Opaque reference background color.
/// @return Contrast ratio in `[1.0F, 21.0F]`.
float ContrastRatio(Color foreground, Color background) noexcept;

/// @brief Selects whichever candidate color achieves higher WCAG contrast against background.
/// @param background Background surface color.
/// @param dark Dark candidate color (defaults to near-black).
/// @param light Light candidate color (defaults to white).
/// @return Either dark or light, whichever yields the higher contrast ratio.
Color PickContrastingColor(Color background,
                           Color dark = Color::Rgb(16, 20, 24),
                           Color light = Color::White()) noexcept;

} // namespace huxerui::colorpicker
