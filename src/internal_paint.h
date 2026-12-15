#pragma once

#include <huxerui/bitmap.h>
#include <huxerui/colorpicker/color_space.h>
#include <huxerui/colorpicker/components.h>
#include <huxerui/colorpicker/style.h>
#include <huxerui/paint.h>
#include <huxerui/theme.h>
#include <huxerui/vector.h>

#include <cstdint>
#include <optional>
#include <string>

namespace huxerui::colorpicker::detail {

constexpr float kOklchMaxDisplayChroma = 0.37F;
constexpr float kMinInteractiveTrackExtent = 24.0F;

bool ColorsApproximatelyEqual(Color a, Color b, float tolerance = 1.0F / 510.0F) noexcept;

ColorPickerStyle ResolveEffectiveStyle(const ThemeSpec& theme,
                                       const ColorPickerStyle& env_style,
                                       const std::optional<ColorPickerStyle>& explicit_style);

FocusRing ResolveEffectiveFocusRing(const ThemeSpec& theme, const ColorPickerStyle& style) noexcept;

void PaintCheckerboard(PaintContext& paint,
                       Rect bounds,
                       Color light,
                       Color dark,
                       float cell_size,
                       float corner_radius);

void PaintReticleThumb(PaintContext& paint,
                       Point center,
                       float radius,
                       float stroke_width,
                       Color fill,
                       bool focused,
                       const FocusRing& focus_ring);

void PaintTrackThumb(PaintContext& paint,
                     Point center,
                     float radius,
                     Color fill,
                     bool hovered,
                     bool pressed,
                     bool focused,
                     const FocusRing& focus_ring);

void PaintCheckmark(PaintContext& paint, Rect bounds, Color stroke_color);

VectorAsset MakeEyedropperIconAsset();

Bitmap BuildColorAreaBitmap(ColorSpaceModel model, float hue_degrees, std::uint32_t width, std::uint32_t height);

LinearGradient MakeHueSpectrumGradient(Axis axis, ColorSpaceModel model);

std::string FormatFormatTag(ColorFormat format);

} // namespace huxerui::colorpicker::detail
