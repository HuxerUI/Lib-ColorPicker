#include "internal_paint.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace huxerui::colorpicker {

ColorPickerStyle ColorPickerStyle::Default() {
  return {};
}

ColorPickerStyle ColorPickerStyle::FromTheme(const ThemeSpec& theme) {
  ColorPickerStyle style = ColorPickerStyle::Default();
  const bool dark = theme.brightness == ThemeBrightness::Dark;

  style.background = theme.colors.surface_container;
  style.border = Border{
      Color{
          theme.colors.outline.red,
          theme.colors.outline.green,
          theme.colors.outline.blue,
          dark ? 0.34F : 0.24F,
      },
      1.0F,
  };
  style.corner_radii = CornerRadii{theme.shapes.medium};
  style.area_corner_radius = std::max(4.0F, theme.shapes.small - 2.0F);
  style.area_border = Color{
      theme.colors.on_surface.red,
      theme.colors.on_surface.green,
      theme.colors.on_surface.blue,
      dark ? 0.22F : 0.14F,
  };
  style.slider_border = style.area_border;
  style.swatch_border = Color{
      theme.colors.on_surface.red,
      theme.colors.on_surface.green,
      theme.colors.on_surface.blue,
      dark ? 0.26F : 0.16F,
  };
  style.swatch_selected_ring = theme.colors.primary;
  style.checker_light = dark ? Color::Rgb(62, 68, 76) : Color::Rgb(255, 255, 255);
  style.checker_dark = dark ? Color::Rgb(42, 46, 52) : Color::Rgb(220, 224, 229);
  style.label_style = TextStyle{
      Font::System(theme.typography.body_small).WithFamily(theme.typography.family),
      theme.colors.on_surface_variant,
  };
  style.value_style = TextStyle{
      Font::System(theme.typography.body_medium).WithFamily(theme.typography.family),
      theme.colors.on_surface,
  };
  style.validation_error = theme.colors.error;
  style.gamut_boundary_color = dark ? Color::Rgb(255, 255, 255, 0.78F) : Color::Rgb(255, 255, 255, 0.72F);
  return style;
}

std::vector<SwatchItem> PresetPalettes::Basic() {
  return {
      {Color::Rgb(239, 68, 68), "Red"},
      {Color::Rgb(249, 115, 22), "Orange"},
      {Color::Rgb(245, 158, 11), "Amber"},
      {Color::Rgb(234, 179, 8), "Yellow"},
      {Color::Rgb(132, 204, 22), "Lime"},
      {Color::Rgb(34, 197, 94), "Green"},
      {Color::Rgb(20, 184, 166), "Teal"},
      {Color::Rgb(6, 182, 212), "Cyan"},
      {Color::Rgb(14, 165, 233), "Sky"},
      {Color::Rgb(31, 111, 235), "Blue"},
      {Color::Rgb(99, 102, 241), "Indigo"},
      {Color::Rgb(168, 85, 247), "Purple"},
      {Color::Rgb(236, 72, 153), "Pink"},
      {Color::Rgb(244, 63, 94), "Rose"},
      {Color::Rgb(31, 35, 40), "Charcoal"},
      {Color::Rgb(255, 255, 255), "White"},
  };
}

std::vector<SwatchItem> PresetPalettes::Material() {
  return {
      {Color::Rgb(244, 67, 54), "Red 500"},
      {Color::Rgb(233, 30, 99), "Pink 500"},
      {Color::Rgb(156, 39, 176), "Purple 500"},
      {Color::Rgb(103, 58, 183), "Deep Purple 500"},
      {Color::Rgb(63, 81, 181), "Indigo 500"},
      {Color::Rgb(33, 150, 243), "Blue 500"},
      {Color::Rgb(3, 169, 244), "Light Blue 500"},
      {Color::Rgb(0, 188, 212), "Cyan 500"},
      {Color::Rgb(0, 150, 136), "Teal 500"},
      {Color::Rgb(76, 175, 80), "Green 500"},
      {Color::Rgb(139, 195, 74), "Light Green 500"},
      {Color::Rgb(205, 220, 57), "Lime 500"},
      {Color::Rgb(255, 235, 59), "Yellow 500"},
      {Color::Rgb(255, 193, 7), "Amber 500"},
      {Color::Rgb(255, 152, 0), "Orange 500"},
      {Color::Rgb(255, 87, 34), "Deep Orange 500"},
      {Color::Rgb(121, 85, 72), "Brown 500"},
      {Color::Rgb(96, 125, 139), "Blue Grey 500"},
  };
}

std::vector<SwatchItem> PresetPalettes::Pastel() {
  return {
      {Color::Rgb(254, 202, 202), "Pastel Red"},
      {Color::Rgb(254, 215, 170), "Pastel Orange"},
      {Color::Rgb(254, 240, 138), "Pastel Yellow"},
      {Color::Rgb(217, 249, 157), "Pastel Lime"},
      {Color::Rgb(187, 247, 208), "Pastel Green"},
      {Color::Rgb(153, 246, 228), "Pastel Teal"},
      {Color::Rgb(165, 243, 252), "Pastel Cyan"},
      {Color::Rgb(186, 230, 253), "Pastel Sky"},
      {Color::Rgb(191, 219, 254), "Pastel Blue"},
      {Color::Rgb(199, 210, 254), "Pastel Indigo"},
      {Color::Rgb(221, 214, 254), "Pastel Violet"},
      {Color::Rgb(233, 213, 255), "Pastel Purple"},
      {Color::Rgb(245, 208, 254), "Pastel Fuchsia"},
      {Color::Rgb(251, 207, 232), "Pastel Pink"},
      {Color::Rgb(254, 205, 211), "Pastel Rose"},
      {Color::Rgb(229, 231, 235), "Pastel Gray"},
  };
}

std::vector<SwatchItem> PresetPalettes::Grayscale() {
  return {
      {Color::Rgb(0, 0, 0), "Black"},
      {Color::Rgb(28, 28, 30), "Gray 900"},
      {Color::Rgb(58, 58, 60), "Gray 800"},
      {Color::Rgb(88, 88, 92), "Gray 700"},
      {Color::Rgb(118, 118, 124), "Gray 600"},
      {Color::Rgb(148, 148, 154), "Gray 500"},
      {Color::Rgb(178, 178, 184), "Gray 400"},
      {Color::Rgb(208, 208, 214), "Gray 300"},
      {Color::Rgb(234, 234, 238), "Gray 100"},
      {Color::Rgb(255, 255, 255), "White"},
  };
}

namespace detail {

bool ColorsApproximatelyEqual(Color a, Color b, float tolerance) noexcept {
  return std::fabs(a.red - b.red) <= tolerance &&
         std::fabs(a.green - b.green) <= tolerance &&
         std::fabs(a.blue - b.blue) <= tolerance &&
         std::fabs(a.alpha - b.alpha) <= tolerance;
}

ColorPickerStyle ResolveEffectiveStyle(const ThemeSpec& theme,
                                       const ColorPickerStyle& env_style,
                                       const std::optional<ColorPickerStyle>& explicit_style) {
  if (explicit_style.has_value()) {
    return *explicit_style;
  }
  if (env_style != ColorPickerStyle::Default()) {
    return env_style;
  }
  return ColorPickerStyle::FromTheme(theme);
}

FocusRing ResolveEffectiveFocusRing(const ThemeSpec& theme, const ColorPickerStyle& style) noexcept {
  if (style.focus_ring.has_value()) {
    return *style.focus_ring;
  }
  return theme.interactions.focus_ring;
}

void PaintCheckerboard(PaintContext& paint,
                       Rect bounds,
                       Color light,
                       Color dark,
                       float cell_size,
                       float corner_radius) {
  if (bounds.width <= 0.0F || bounds.height <= 0.0F) {
    return;
  }
  const float step = std::max(2.0F, cell_size);
  paint.PushClip(bounds, CornerRadii{corner_radius});
  paint.DrawRect(bounds, light);

  const int cols = static_cast<int>(std::ceil(bounds.width / step));
  const int rows = static_cast<int>(std::ceil(bounds.height / step));
  for (int row = 0; row < rows; ++row) {
    for (int col = (row & 1); col < cols; col += 2) {
      const float x = bounds.x + static_cast<float>(col) * step;
      const float y = bounds.y + static_cast<float>(row) * step;
      const float w = std::min(step, bounds.x + bounds.width - x);
      const float h = std::min(step, bounds.y + bounds.height - y);
      if (w > 0.0F && h > 0.0F) {
        paint.DrawRect(Rect{x, y, w, h}, dark);
      }
    }
  }
  paint.PopClip();
}

void PaintReticleThumb(PaintContext& paint,
                       Point center,
                       float radius,
                       float stroke_width,
                       Color fill,
                       bool focused,
                       const FocusRing& focus_ring) {
  const float r = std::max(3.0F, radius);
  const float sw = std::max(1.0F, stroke_width);

  if (focused && focus_ring.width > 0.0F) {
    paint.DrawArc(center, r + focus_ring.offset + focus_ring.width * 0.5F, 0.0F, 6.2831853F, focus_ring.color,
                  StrokeStyle{.width = focus_ring.width});
  }

  paint.DrawCircle(center, r + 1.0F, Color::Rgb(0, 0, 0, 0.45F));
  paint.DrawCircle(center, r, Color::White());
  const Color opaque_fill{fill.red, fill.green, fill.blue, 1.0F};
  paint.DrawCircle(center, std::max(1.5F, r - sw), opaque_fill);
}

void PaintTrackThumb(PaintContext& paint,
                     Point center,
                     float radius,
                     Color fill,
                     bool hovered,
                     bool pressed,
                     bool focused,
                     const FocusRing& focus_ring) {
  const float scale = pressed ? 1.12F : (hovered ? 1.06F : 1.0F);
  const float r = std::max(4.0F, radius * scale);

  if (focused && focus_ring.width > 0.0F) {
    paint.DrawArc(center, r + focus_ring.offset + focus_ring.width * 0.5F, 0.0F, 6.2831853F, focus_ring.color,
                  StrokeStyle{.width = focus_ring.width});
  }

  paint.DrawCircle(Point{center.x, center.y + 1.0F}, r + 0.5F, Color::Rgb(0, 0, 0, 0.28F));
  paint.DrawCircle(center, r, Color::White());
  paint.DrawArc(center, r - 0.5F, 0.0F, 6.2831853F, Color::Rgb(0, 0, 0, 0.24F), StrokeStyle{.width = 1.0F});
  paint.DrawCircle(center, std::max(2.0F, r - 2.5F), fill);
}

void PaintCheckmark(PaintContext& paint, Rect bounds, Color stroke_color) {
  const float w = bounds.width;
  const float h = bounds.height;
  Path check;
  check.MoveTo(Point{bounds.x + w * 0.25F, bounds.y + h * 0.52F})
      .LineTo(Point{bounds.x + w * 0.43F, bounds.y + h * 0.70F})
      .LineTo(Point{bounds.x + w * 0.76F, bounds.y + h * 0.32F});
  paint.StrokePath(std::move(check), Brush(stroke_color),
                   StrokeStyle{
                       .width = std::clamp(w * 0.10F, 1.5F, 2.5F),
                       .cap = StrokeCap::Round,
                       .join = StrokeJoin::Round,
                   });
}

VectorAsset MakeEyedropperIconAsset() {
  static const VectorAsset cached = [] {
    return VectorAsset::Create(Size{20.0F, 20.0F}, [](VectorBuilder& builder) {
      const StrokeStyle stroke{.width = 1.6F, .cap = StrokeCap::Round, .join = StrokeJoin::Round};
      Path barrel;
      barrel.MoveTo({11.5F, 5.0F})
          .LineTo({15.0F, 8.5F})
          .LineTo({7.8F, 15.7F})
          .LineTo({4.2F, 16.5F})
          .LineTo({5.0F, 12.9F})
          .Close();
      builder.StrokePath(std::move(barrel), Brush(Color::Black()), stroke);

      Path collar;
      collar.MoveTo({10.2F, 3.7F}).LineTo({16.3F, 9.8F});
      builder.StrokePath(std::move(collar), Brush(Color::Black()), stroke);

      Path bulb;
      bulb.MoveTo({12.2F, 5.7F})
          .LineTo({14.2F, 3.7F})
          .QuadraticTo({15.8F, 2.1F}, {17.0F, 3.3F})
          .QuadraticTo({18.2F, 4.5F}, {16.6F, 6.1F})
          .LineTo({14.6F, 8.1F});
      builder.StrokePath(std::move(bulb), Brush(Color::Black()), stroke);
    });
  }();
  return cached;
}

Bitmap BuildColorAreaBitmap(ColorSpaceModel model, float hue_degrees, std::uint32_t width, std::uint32_t height) {
  const std::uint32_t w = std::max<std::uint32_t>(2, width);
  const std::uint32_t h = std::max<std::uint32_t>(2, height);
  const float hue = NormalizeHue(hue_degrees);

  std::vector<std::byte> pixels(static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4U);
  for (std::uint32_t y = 0; y < h; ++y) {
    const float v_norm = 1.0F - static_cast<float>(y) / static_cast<float>(h - 1);
    for (std::uint32_t x = 0; x < w; ++x) {
      const float u_norm = static_cast<float>(x) / static_cast<float>(w - 1);
      Color sample;
      switch (model) {
        case ColorSpaceModel::Hsv:
          sample = FromHsv(HsvColor{.h = hue, .s = u_norm, .v = v_norm, .a = 1.0F});
          break;
        case ColorSpaceModel::Hsl:
          sample = FromHsl(HslColor{.h = hue, .s = u_norm, .l = v_norm, .a = 1.0F});
          break;
        case ColorSpaceModel::Oklch:
          sample = FromOklch(OklchColor{.l = v_norm, .c = u_norm * kOklchMaxDisplayChroma, .h = hue, .alpha = 1.0F});
          break;
      }

      const std::size_t offset = (static_cast<std::size_t>(y) * static_cast<std::size_t>(w) + x) * 4U;
      pixels[offset + 0] = static_cast<std::byte>(std::lround(std::clamp(sample.red, 0.0F, 1.0F) * 255.0F));
      pixels[offset + 1] = static_cast<std::byte>(std::lround(std::clamp(sample.green, 0.0F, 1.0F) * 255.0F));
      pixels[offset + 2] = static_cast<std::byte>(std::lround(std::clamp(sample.blue, 0.0F, 1.0F) * 255.0F));
      pixels[offset + 3] = static_cast<std::byte>(255U);
    }
  }

  return Bitmap::FromRgba8(w, h, std::move(pixels), 1.0F);
}

LinearGradient MakeHueSpectrumGradient(Axis axis, ColorSpaceModel model) {
  LinearGradient gradient;
  if (axis == Axis::Horizontal) {
    gradient.start = Point{0.0F, 0.5F};
    gradient.end = Point{1.0F, 0.5F};
  } else {
    gradient.start = Point{0.5F, 0.0F};
    gradient.end = Point{0.5F, 1.0F};
  }

  constexpr int kStopCount = 12;
  gradient.stops.reserve(static_cast<std::size_t>(kStopCount) + 1);
  for (int i = 0; i <= kStopCount; ++i) {
    const float t = static_cast<float>(i) / static_cast<float>(kStopCount);
    const float hue = t * 360.0F;
    Color stop_color;
    if (model == ColorSpaceModel::Oklch) {
      stop_color = FromOklch(OklchColor{.l = 0.70F, .c = 0.16F, .h = hue, .alpha = 1.0F});
    } else {
      stop_color = FromHsv(HsvColor{.h = hue, .s = 1.0F, .v = 1.0F, .a = 1.0F});
    }
    gradient.stops.push_back(GradientStop{.offset = t, .color = stop_color});
  }
  return gradient;
}

std::string FormatFormatTag(ColorFormat format) {
  switch (format) {
    case ColorFormat::Hex:
      return "HEX";
    case ColorFormat::Rgb:
      return "RGB";
    case ColorFormat::Hsl:
      return "HSL";
    case ColorFormat::Oklch:
      return "OKLCH";
  }
  return "HEX";
}

} // namespace detail
} // namespace huxerui::colorpicker
