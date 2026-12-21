#include <huxerui/colorpicker/components.h>

#include "internal_paint.h"

#include <huxerui/environment.h>
#include <huxerui/modifier.h>
#include <huxerui/paint.h>
#include <huxerui/semantics.h>
#include <huxerui/text_input.h>
#include <huxerui/theme.h>
#include <huxerui/validation.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>

namespace huxerui::colorpicker {
namespace detail {

struct AreaConfig {
  Color value;
  ColorSpaceModel model = ColorSpaceModel::Hsv;
  std::optional<float> explicit_hue{};
  bool show_gamut_boundary = true;
  std::optional<ColorPickerStyle> explicit_style{};
  StringVariant label{"Color area"};
};

struct HueSliderConfig {
  float hue = 0.0F;
  Axis orientation = Axis::Horizontal;
  ColorSpaceModel spectrum = ColorSpaceModel::Hsv;
  std::optional<ColorPickerStyle> explicit_style{};
  StringVariant label{"Hue"};
};

struct AlphaSliderConfig {
  Color color;
  Axis orientation = Axis::Horizontal;
  std::optional<ColorPickerStyle> explicit_style{};
  StringVariant label{"Opacity"};
};

struct ChannelSliderConfig {
  Color color;
  ColorChannel channel = ColorChannel::Red;
  Axis orientation = Axis::Horizontal;
  float preserve_hue = 0.0F;
  std::optional<ColorPickerStyle> explicit_style{};
  std::optional<StringVariant> label{};
};

struct SwatchConfig {
  Color color;
  std::optional<Color> reference_color{};
  bool selected = false;
  std::optional<float> size{};
  bool circle = false;
  std::optional<ColorPickerStyle> explicit_style{};
  std::optional<StringVariant> label{};
};

struct SwatchesConfig {
  std::vector<SwatchItem> items;
  std::optional<Color> selected{};
  std::size_t columns = 0;
  std::optional<float> swatch_size{};
  bool circle = false;
  std::optional<ColorPickerStyle> explicit_style{};
  StringVariant label{"Color swatches"};
};

struct InputConfig {
  Color value;
  std::optional<ColorFormat> controlled_format{};
  std::vector<ColorFormat> available_formats{
      ColorFormat::Hex,
      ColorFormat::Rgb,
      ColorFormat::Hsl,
      ColorFormat::Oklch,
  };
  bool show_alpha = true;
  std::optional<ColorPickerStyle> explicit_style{};
  StringVariant label{"Color value"};
};

namespace {

float ResolveAreaHue(const AreaConfig& config, float cached_hue) noexcept {
  if (config.explicit_hue.has_value()) {
    return NormalizeHue(*config.explicit_hue);
  }
  switch (config.model) {
    case ColorSpaceModel::Hsv:
      return ToHsv(config.value, cached_hue).h;
    case ColorSpaceModel::Hsl:
      return ToHsl(config.value, cached_hue).h;
    case ColorSpaceModel::Oklch:
      return ToOklch(config.value, cached_hue).h;
  }
  return cached_hue;
}

Point ColorToAreaCoords(const AreaConfig& config, float hue) noexcept {
  switch (config.model) {
    case ColorSpaceModel::Hsv: {
      const HsvColor hsv = ToHsv(config.value, hue);
      return Point{hsv.s, hsv.v};
    }
    case ColorSpaceModel::Hsl: {
      const HslColor hsl = ToHsl(config.value, hue);
      return Point{hsl.s, hsl.l};
    }
    case ColorSpaceModel::Oklch: {
      const OklchColor lch = ToOklch(config.value, hue);
      return Point{std::clamp(lch.c / kOklchMaxDisplayChroma, 0.0F, 1.0F), lch.l};
    }
  }
  return Point{0.0F, 0.0F};
}

Color AreaCoordsToColor(ColorSpaceModel model, float hue, float u, float v, float alpha) noexcept {
  const float cu = std::clamp(u, 0.0F, 1.0F);
  const float cv = std::clamp(v, 0.0F, 1.0F);
  switch (model) {
    case ColorSpaceModel::Hsv:
      return FromHsv(HsvColor{.h = hue, .s = cu, .v = cv, .a = alpha});
    case ColorSpaceModel::Hsl:
      return FromHsl(HslColor{.h = hue, .s = cu, .l = cv, .a = alpha});
    case ColorSpaceModel::Oklch:
      return FromOklch(OklchColor{.l = cv, .c = cu * kOklchMaxDisplayChroma, .h = hue, .alpha = alpha});
  }
  return Color::Black();
}

struct AreaSurfaceModifier {
  class Extension;

  AreaConfig config;
  ColorPickerStyle style;
  FocusRing focus_ring;
  EventEmitter events;
};

class AreaSurfaceModifier::Extension final : public NodeExtension {
public:
  Extension(ViewNode& node, const AreaSurfaceModifier& spec) {
    Update(node, spec);
  }

  void Update(ViewNode&, const AreaSurfaceModifier& spec) {
    const ColorSpaceModel prev_model = spec_.config.model;
    const float prev_hue = resolved_hue_;
    spec_ = spec;
    spec_.config.value = ClampColor(spec_.config.value);

    const bool external_changed = !has_last_emitted_ || !ColorsApproximatelyEqual(spec_.config.value, last_emitted_);
    if (spec_.config.explicit_hue.has_value()) {
      resolved_hue_ = NormalizeHue(*spec_.config.explicit_hue);
    } else if (external_changed) {
      resolved_hue_ = ResolveAreaHue(spec_.config, resolved_hue_);
    }

    if (prev_model != spec_.config.model || std::fabs(prev_hue - resolved_hue_) > 0.05F) {
      cached_bitmap_ = Bitmap{};
    }

    InvalidatePaint(PaintInvalidation::Both);
    InvalidateSemantics();
  }

  bool HitTest(ViewNode& node, Point local) const override {
    const Rect b = node.Bounds();
    return local.x >= 0.0F && local.y >= 0.0F && local.x <= b.width && local.y <= b.height;
  }

  bool HoverHitTest(ViewNode& node, Point local) const override {
    return HitTest(node, local);
  }

  void OnFocusChanged(ViewNode&, bool focused, bool) override {
    if (focused_ != focused) {
      focused_ = focused;
      InvalidatePaint(PaintInvalidation::Foreground);
    }
  }

  PointerResult OnPointer(ViewNode& node, const PointerEvent& event) override {
    const Rect bounds = node.Bounds();
    const auto sample_at = [&](Point local) -> Color {
      const float w = std::max(1.0F, bounds.width);
      const float h = std::max(1.0F, bounds.height);
      const float u = std::clamp(local.x / w, 0.0F, 1.0F);
      const float v = std::clamp(1.0F - (local.y / h), 0.0F, 1.0F);
      return AreaCoordsToColor(spec_.config.model, resolved_hue_, u, v, spec_.config.value.alpha);
    };

    if (event.type == PointerEventType::Down && event.changed_button == PointerButton::Primary) {
      dragging_ = true;
      drag_pointer_id_ = event.pointer_id;
      const Color next = sample_at(event.position);
      last_emitted_ = next;
      has_last_emitted_ = true;
      spec_.events.Emit<ColorPickerEvents::Started>(spec_.config.value);
      spec_.events.Emit<ColorPickerEvents::Changed>(next);
      return PointerResult::Capture;
    }

    if (!dragging_ || event.pointer_id != drag_pointer_id_) {
      return PointerResult::Ignored;
    }

    if (event.type == PointerEventType::Move) {
      const Color next = sample_at(event.position);
      last_emitted_ = next;
      has_last_emitted_ = true;
      spec_.events.Emit<ColorPickerEvents::Changed>(next);
      return PointerResult::Capture;
    }

    if (event.type == PointerEventType::Up) {
      const Color next = sample_at(event.position);
      dragging_ = false;
      last_emitted_ = next;
      has_last_emitted_ = true;
      spec_.events.Emit<ColorPickerEvents::Changed>(next);
      spec_.events.Emit<ColorPickerEvents::Committed>(next);
      return PointerResult::Handled;
    }

    if (event.type == PointerEventType::Cancel) {
      dragging_ = false;
      spec_.events.Emit<ColorPickerEvents::Canceled>();
      return PointerResult::Handled;
    }

    return PointerResult::Ignored;
  }

  bool OnKey(ViewNode&, const KeyEvent& event) override {
    if (event.type != KeyEventType::Down) {
      return false;
    }

    const float step = event.modifiers.shift ? 0.10F : ((event.modifiers.alt || event.modifiers.control) ? 0.002F : 0.01F);
    Point coords = ColorToAreaCoords(spec_.config, resolved_hue_);
    bool handled = true;

    switch (event.key) {
      case Key::ArrowLeft:
        coords.x = std::clamp(coords.x - step, 0.0F, 1.0F);
        break;
      case Key::ArrowRight:
        coords.x = std::clamp(coords.x + step, 0.0F, 1.0F);
        break;
      case Key::ArrowDown:
        coords.y = std::clamp(coords.y - step, 0.0F, 1.0F);
        break;
      case Key::ArrowUp:
        coords.y = std::clamp(coords.y + step, 0.0F, 1.0F);
        break;
      case Key::PageDown:
        coords.y = std::clamp(coords.y - 0.10F, 0.0F, 1.0F);
        break;
      case Key::PageUp:
        coords.y = std::clamp(coords.y + 0.10F, 0.0F, 1.0F);
        break;
      case Key::Home:
        if (event.modifiers.shift) {
          coords.y = 0.0F;
        } else {
          coords.x = 0.0F;
        }
        break;
      case Key::End:
        if (event.modifiers.shift) {
          coords.y = 1.0F;
        } else {
          coords.x = 1.0F;
        }
        break;
      default:
        handled = false;
        break;
    }

    if (!handled) {
      return false;
    }

    const Color next = AreaCoordsToColor(spec_.config.model, resolved_hue_, coords.x, coords.y, spec_.config.value.alpha);
    last_emitted_ = next;
    has_last_emitted_ = true;
    spec_.events.Emit<ColorPickerEvents::Started>(spec_.config.value);
    spec_.events.Emit<ColorPickerEvents::Changed>(next);
    spec_.events.Emit<ColorPickerEvents::Committed>(next);
    return true;
  }

  void BuildSemantics(SemanticBuilder& builder) const override {
    const Point coords = ColorToAreaCoords(spec_.config, resolved_hue_);
    const int x_pct = static_cast<int>(std::lround(coords.x * 100.0F));
    const int y_pct = static_cast<int>(std::lround(coords.y * 100.0F));
    const std::string hex = FormatHex(spec_.config.value);

    std::string value_text;
    switch (spec_.config.model) {
      case ColorSpaceModel::Hsv:
        value_text = hex + ", Saturation " + std::to_string(x_pct) + "%, Value " + std::to_string(y_pct) + "%";
        break;
      case ColorSpaceModel::Hsl:
        value_text = hex + ", Saturation " + std::to_string(x_pct) + "%, Lightness " + std::to_string(y_pct) + "%";
        break;
      case ColorSpaceModel::Oklch:
        value_text = hex + ", Chroma " + std::to_string(x_pct) + "%, Lightness " + std::to_string(y_pct) + "%";
        break;
    }

    builder.SetOwner(Semantics{
        .role = SemanticRole::Slider,
        .label = spec_.config.label,
        .value = value_text,
        .hint = "Use arrow keys to adjust 2D color coordinates",
        .range = SemanticRange{.minimum = 0.0, .maximum = 100.0, .current = static_cast<double>(x_pct), .step = 1.0},
    });
    builder.AddAction(0, SemanticActionKind::Increment);
    builder.AddAction(0, SemanticActionKind::Decrement);
    builder.AddAction(0, SemanticActionKind::SetValue);
  }

  bool OnSemanticAction(std::uint64_t local_id, const SemanticAction& action) override {
    if (local_id != 0) {
      return false;
    }
    Point coords = ColorToAreaCoords(spec_.config, resolved_hue_);
    if (action.kind == SemanticActionKind::Increment) {
      coords.x = std::clamp(coords.x + 0.05F, 0.0F, 1.0F);
    } else if (action.kind == SemanticActionKind::Decrement) {
      coords.x = std::clamp(coords.x - 0.05F, 0.0F, 1.0F);
    } else if (action.kind == SemanticActionKind::SetValue) {
      const auto* target = std::get_if<double>(&action.value);
      if (target == nullptr || !std::isfinite(*target)) {
        return false;
      }
      coords.x = std::clamp(static_cast<float>(*target / 100.0), 0.0F, 1.0F);
    } else {
      return false;
    }

    const Color next = AreaCoordsToColor(spec_.config.model, resolved_hue_, coords.x, coords.y, spec_.config.value.alpha);
    last_emitted_ = next;
    has_last_emitted_ = true;
    spec_.events.Emit<ColorPickerEvents::Started>(spec_.config.value);
    spec_.events.Emit<ColorPickerEvents::Changed>(next);
    spec_.events.Emit<ColorPickerEvents::Committed>(next);
    return true;
  }

  void PaintBehindContent(const ViewNode& node, PaintContext& paint) const override {
    const Rect bounds{0.0F, 0.0F, node.Bounds().width, node.Bounds().height};
    if (bounds.width <= 0.0F || bounds.height <= 0.0F) {
      return;
    }
    const float radius = spec_.style.area_corner_radius;

    paint.PushClip(bounds, CornerRadii{radius});
    if (spec_.config.model == ColorSpaceModel::Hsv) {
      const Color pure_hue = FromHsv(HsvColor{.h = resolved_hue_, .s = 1.0F, .v = 1.0F, .a = 1.0F});
      paint.DrawRect(bounds, LinearGradient{
                                 .start = {0.0F, 0.5F},
                                 .end = {1.0F, 0.5F},
                                 .stops = {{0.0F, Color::White()}, {1.0F, pure_hue}},
                             });
      paint.DrawRect(bounds, LinearGradient{
                                 .start = {0.5F, 0.0F},
                                 .end = {0.5F, 1.0F},
                                 .stops = {{0.0F, Color::Rgb(0, 0, 0, 0.0F)}, {1.0F, Color::Black()}},
                             });
    } else {
      if (!cached_bitmap_.HasValue()) {
        cached_bitmap_ = BuildColorAreaBitmap(spec_.config.model, resolved_hue_, 96U, 96U);
      }
      paint.DrawImage(cached_bitmap_, bounds, ImageSampling::Linear, 1.0F);

      if (spec_.config.model == ColorSpaceModel::Oklch && spec_.config.show_gamut_boundary) {
        Path boundary;
        constexpr int kSteps = 40;
        for (int i = 0; i <= kSteps; ++i) {
          const float l = static_cast<float>(i) / static_cast<float>(kSteps);
          const float max_c = MaxSrgbChroma(l, resolved_hue_);
          const float x = bounds.x + std::clamp(max_c / kOklchMaxDisplayChroma, 0.0F, 1.0F) * bounds.width;
          const float y = bounds.y + (1.0F - l) * bounds.height;
          if (i == 0) {
            boundary.MoveTo(Point{x, y});
          } else {
            boundary.LineTo(Point{x, y});
          }
        }
        paint.StrokePath(std::move(boundary), Brush(spec_.style.gamut_boundary_color),
                         StrokeStyle{.width = 1.25F, .cap = StrokeCap::Round, .join = StrokeJoin::Round});
      }
    }
    paint.PopClip();

    paint.DrawBorder(bounds, spec_.style.area_border, StrokeStyle{.width = 1.0F}, CornerRadii{radius});
  }

  void PaintAboveContent(const ViewNode& node, PaintContext& paint) const override {
    const Rect bounds{0.0F, 0.0F, node.Bounds().width, node.Bounds().height};
    if (bounds.width <= 0.0F || bounds.height <= 0.0F) {
      return;
    }

    const Point coords = ColorToAreaCoords(spec_.config, resolved_hue_);
    const Point center{
        bounds.x + std::clamp(coords.x, 0.0F, 1.0F) * bounds.width,
        bounds.y + (1.0F - std::clamp(coords.y, 0.0F, 1.0F)) * bounds.height,
    };
    PaintReticleThumb(paint, center, spec_.style.area_thumb_radius, spec_.style.area_thumb_stroke_width,
                      spec_.config.value, focused_, spec_.focus_ring);
  }

private:
  AreaSurfaceModifier spec_;
  float resolved_hue_ = 0.0F;
  bool dragging_ = false;
  std::int64_t drag_pointer_id_ = 0;
  bool focused_ = false;
  bool has_last_emitted_ = false;
  Color last_emitted_{};
  mutable Bitmap cached_bitmap_{};
};

[[huxerui::composable]] View BuildColorArea(std::shared_ptr<AreaConfig> config) {
  const ThemeSpec& theme = UseTheme();
  const ColorPickerStyle style = ResolveEffectiveStyle(theme, UseEnvironment<ColorPickerStyle>(), config->explicit_style);
  const FocusRing focus_ring = ResolveEffectiveFocusRing(theme, style);
  const EventEmitter events = UseEvents();

  return Canvas([](PaintContext&, Size) {})
      .With(Frame{.min_width = 120.0F, .min_height = style.area_height},
            Focusable(true),
            PointerCursor(PointerCursorKind::Crosshair),
            AreaSurfaceModifier{
                .config = *config,
                .style = style,
                .focus_ring = focus_ring,
                .events = events,
            });
}

Rect ComputeCenteredTrackRect(Rect outer, Axis axis, float thickness, float thumb_radius) noexcept {
  const float inset = std::max(0.0F, thumb_radius);
  if (axis == Axis::Horizontal) {
    const float h = std::min(outer.height, std::max(4.0F, thickness));
    const float w = std::max(1.0F, outer.width - inset * 2.0F);
    return Rect{outer.x + inset, outer.y + (outer.height - h) * 0.5F, w, h};
  }
  const float w = std::min(outer.width, std::max(4.0F, thickness));
  const float h = std::max(1.0F, outer.height - inset * 2.0F);
  return Rect{outer.x + (outer.width - w) * 0.5F, outer.y + inset, w, h};
}

float PointerToTrackFraction(Rect track, Axis axis, Point local, bool vertical_bottom_is_zero) noexcept {
  if (axis == Axis::Horizontal) {
    const float denom = std::max(1.0F, track.width);
    return std::clamp((local.x - track.x) / denom, 0.0F, 1.0F);
  }
  const float denom = std::max(1.0F, track.height);
  const float raw = std::clamp((local.y - track.y) / denom, 0.0F, 1.0F);
  return vertical_bottom_is_zero ? (1.0F - raw) : raw;
}

Point TrackFractionToCenter(Rect track, Axis axis, float fraction, bool vertical_bottom_is_zero) noexcept {
  const float t = std::clamp(fraction, 0.0F, 1.0F);
  if (axis == Axis::Horizontal) {
    return Point{track.x + t * track.width, track.y + track.height * 0.5F};
  }
  const float y_frac = vertical_bottom_is_zero ? (1.0F - t) : t;
  return Point{track.x + track.width * 0.5F, track.y + y_frac * track.height};
}

struct HueSliderModifier {
  class Extension;

  HueSliderConfig config;
  ColorPickerStyle style;
  FocusRing focus_ring;
  EventEmitter events;
};

class HueSliderModifier::Extension final : public NodeExtension {
public:
  Extension(ViewNode& node, const HueSliderModifier& spec) {
    Update(node, spec);
  }

  void Update(ViewNode&, const HueSliderModifier& spec) {
    spec_ = spec;
    spec_.config.hue = NormalizeHue(spec_.config.hue);
    InvalidatePaint(PaintInvalidation::Both);
    InvalidateSemantics();
  }

  bool HitTest(ViewNode& node, Point local) const override {
    const Rect b = node.Bounds();
    return local.x >= 0.0F && local.y >= 0.0F && local.x <= b.width && local.y <= b.height;
  }

  bool HoverHitTest(ViewNode& node, Point local) const override {
    return HitTest(node, local);
  }

  void OnHover(ViewNode&, const HoverEvent& event) override {
    const bool next = event.type != HoverEventType::Leave;
    if (hovered_ != next) {
      hovered_ = next;
      InvalidatePaint(PaintInvalidation::Foreground);
    }
  }

  void OnFocusChanged(ViewNode&, bool focused, bool) override {
    if (focused_ != focused) {
      focused_ = focused;
      InvalidatePaint(PaintInvalidation::Foreground);
    }
  }

  PointerResult OnPointer(ViewNode& node, const PointerEvent& event) override {
    const Rect outer{0.0F, 0.0F, node.Bounds().width, node.Bounds().height};
    const Rect track = ComputeCenteredTrackRect(outer, spec_.config.orientation, spec_.style.slider_thickness,
                                                spec_.style.slider_thumb_radius);
    const auto hue_at = [&](Point local) -> float {
      const float frac = PointerToTrackFraction(track, spec_.config.orientation, local, false);
      return std::clamp(frac * 360.0F, 0.0F, 359.99F);
    };

    if (event.type == PointerEventType::Down && event.changed_button == PointerButton::Primary) {
      dragging_ = true;
      drag_pointer_id_ = event.pointer_id;
      const float next = hue_at(event.position);
      InvalidatePaint(PaintInvalidation::Foreground);
      spec_.events.Emit<ColorChannelEvents::Started>(spec_.config.hue);
      spec_.events.Emit<ColorChannelEvents::Changed>(next);
      return PointerResult::Capture;
    }

    if (!dragging_ || event.pointer_id != drag_pointer_id_) {
      return PointerResult::Ignored;
    }

    if (event.type == PointerEventType::Move) {
      const float next = hue_at(event.position);
      spec_.events.Emit<ColorChannelEvents::Changed>(next);
      return PointerResult::Capture;
    }

    if (event.type == PointerEventType::Up) {
      const float next = hue_at(event.position);
      dragging_ = false;
      InvalidatePaint(PaintInvalidation::Foreground);
      spec_.events.Emit<ColorChannelEvents::Changed>(next);
      spec_.events.Emit<ColorChannelEvents::Committed>(next);
      return PointerResult::Handled;
    }

    if (event.type == PointerEventType::Cancel) {
      dragging_ = false;
      InvalidatePaint(PaintInvalidation::Foreground);
      spec_.events.Emit<ColorChannelEvents::Canceled>();
      return PointerResult::Handled;
    }

    return PointerResult::Ignored;
  }

  bool OnKey(ViewNode&, const KeyEvent& event) override {
    if (event.type != KeyEventType::Down) {
      return false;
    }
    const float step = event.modifiers.shift ? 15.0F : 1.0F;
    float next = spec_.config.hue;
    bool handled = true;

    switch (event.key) {
      case Key::ArrowLeft:
      case Key::ArrowDown:
        next = std::clamp(next - step, 0.0F, 359.99F);
        break;
      case Key::ArrowRight:
      case Key::ArrowUp:
        next = std::clamp(next + step, 0.0F, 359.99F);
        break;
      case Key::PageDown:
        next = std::clamp(next - 30.0F, 0.0F, 359.99F);
        break;
      case Key::PageUp:
        next = std::clamp(next + 30.0F, 0.0F, 359.99F);
        break;
      case Key::Home:
        next = 0.0F;
        break;
      case Key::End:
        next = 359.0F;
        break;
      default:
        handled = false;
        break;
    }

    if (!handled) {
      return false;
    }

    spec_.events.Emit<ColorChannelEvents::Started>(spec_.config.hue);
    spec_.events.Emit<ColorChannelEvents::Changed>(next);
    spec_.events.Emit<ColorChannelEvents::Committed>(next);
    return true;
  }

  void BuildSemantics(SemanticBuilder& builder) const override {
    const int deg = static_cast<int>(std::lround(spec_.config.hue));
    builder.SetOwner(Semantics{
        .role = SemanticRole::Slider,
        .label = spec_.config.label,
        .value = std::to_string(deg) + " deg",
        .range = SemanticRange{.minimum = 0.0, .maximum = 360.0, .current = static_cast<double>(spec_.config.hue), .step = 1.0},
    });
    builder.AddAction(0, SemanticActionKind::Increment);
    builder.AddAction(0, SemanticActionKind::Decrement);
    builder.AddAction(0, SemanticActionKind::SetValue);
  }

  bool OnSemanticAction(std::uint64_t local_id, const SemanticAction& action) override {
    if (local_id != 0) {
      return false;
    }
    float next = spec_.config.hue;
    if (action.kind == SemanticActionKind::Increment) {
      next = std::clamp(next + 5.0F, 0.0F, 359.99F);
    } else if (action.kind == SemanticActionKind::Decrement) {
      next = std::clamp(next - 5.0F, 0.0F, 359.99F);
    } else if (action.kind == SemanticActionKind::SetValue) {
      const auto* target = std::get_if<double>(&action.value);
      if (target == nullptr || !std::isfinite(*target)) {
        return false;
      }
      next = std::clamp(static_cast<float>(*target), 0.0F, 359.99F);
    } else {
      return false;
    }
    spec_.events.Emit<ColorChannelEvents::Started>(spec_.config.hue);
    spec_.events.Emit<ColorChannelEvents::Changed>(next);
    spec_.events.Emit<ColorChannelEvents::Committed>(next);
    return true;
  }

  void PaintBehindContent(const ViewNode& node, PaintContext& paint) const override {
    const Rect outer{0.0F, 0.0F, node.Bounds().width, node.Bounds().height};
    if (outer.width <= 0.0F || outer.height <= 0.0F) {
      return;
    }
    const Rect track = ComputeCenteredTrackRect(outer, spec_.config.orientation, spec_.style.slider_thickness,
                                                spec_.style.slider_thumb_radius);
    const float radius = std::min(spec_.style.slider_corner_radius, std::min(track.width, track.height) * 0.5F);
    paint.DrawRect(track, MakeHueSpectrumGradient(spec_.config.orientation, spec_.config.spectrum), CornerRadii{radius});
    paint.DrawBorder(track, spec_.style.slider_border, StrokeStyle{.width = 1.0F}, CornerRadii{radius});
  }

  void PaintAboveContent(const ViewNode& node, PaintContext& paint) const override {
    const Rect outer{0.0F, 0.0F, node.Bounds().width, node.Bounds().height};
    if (outer.width <= 0.0F || outer.height <= 0.0F) {
      return;
    }
    const Rect track = ComputeCenteredTrackRect(outer, spec_.config.orientation, spec_.style.slider_thickness,
                                                spec_.style.slider_thumb_radius);
    const float fraction = std::clamp(spec_.config.hue / 360.0F, 0.0F, 1.0F);
    const Point center = TrackFractionToCenter(track, spec_.config.orientation, fraction, false);
    const Color thumb_fill =
        spec_.config.spectrum == ColorSpaceModel::Oklch
            ? FromOklch(OklchColor{.l = 0.70F, .c = 0.16F, .h = spec_.config.hue, .alpha = 1.0F})
            : FromHsv(HsvColor{.h = spec_.config.hue, .s = 1.0F, .v = 1.0F, .a = 1.0F});
    PaintTrackThumb(paint, center, spec_.style.slider_thumb_radius, thumb_fill, hovered_, dragging_, focused_,
                    spec_.focus_ring);
  }

private:
  HueSliderModifier spec_;
  bool hovered_ = false;
  bool dragging_ = false;
  std::int64_t drag_pointer_id_ = 0;
  bool focused_ = false;
};

[[huxerui::composable]] View BuildHueSlider(std::shared_ptr<HueSliderConfig> config) {
  const ThemeSpec& theme = UseTheme();
  const ColorPickerStyle style = ResolveEffectiveStyle(theme, UseEnvironment<ColorPickerStyle>(), config->explicit_style);
  const FocusRing focus_ring = ResolveEffectiveFocusRing(theme, style);
  const EventEmitter events = UseEvents();
  const float cross = std::max(kMinInteractiveTrackExtent, style.slider_thumb_radius * 2.0F + 6.0F);
  const Frame frame = config->orientation == Axis::Horizontal
                          ? Frame{.height = cross, .min_width = 96.0F}
                          : Frame{.width = cross, .min_height = 96.0F};

  return Canvas([](PaintContext&, Size) {})
      .With(frame,
            Focusable(true),
            PointerCursor(PointerCursorKind::Hand),
            HueSliderModifier{
                .config = *config,
                .style = style,
                .focus_ring = focus_ring,
                .events = events,
            });
}

struct ChannelRangeSpec {
  float min_value = 0.0F;
  float max_value = 1.0F;
  float small_step = 0.01F;
  float large_step = 0.10F;
  const char* default_label = "Channel";
  const char* unit_suffix = "%";
  float display_scale = 100.0F;
  bool needs_checkerboard = false;
};

ChannelRangeSpec DescribeChannel(ColorChannel channel) noexcept {
  switch (channel) {
    case ColorChannel::Red:
      return {0.0F, 1.0F, 1.0F / 255.0F, 16.0F / 255.0F, "Red", "", 255.0F, false};
    case ColorChannel::Green:
      return {0.0F, 1.0F, 1.0F / 255.0F, 16.0F / 255.0F, "Green", "", 255.0F, false};
    case ColorChannel::Blue:
      return {0.0F, 1.0F, 1.0F / 255.0F, 16.0F / 255.0F, "Blue", "", 255.0F, false};
    case ColorChannel::Alpha:
      return {0.0F, 1.0F, 0.01F, 0.10F, "Opacity", "%", 100.0F, true};
    case ColorChannel::Hue:
      return {0.0F, 359.99F, 1.0F, 15.0F, "Hue", " deg", 1.0F, false};
    case ColorChannel::HsvSaturation:
      return {0.0F, 1.0F, 0.01F, 0.10F, "HSV Saturation", "%", 100.0F, false};
    case ColorChannel::HsvValue:
      return {0.0F, 1.0F, 0.01F, 0.10F, "HSV Value", "%", 100.0F, false};
    case ColorChannel::HslSaturation:
      return {0.0F, 1.0F, 0.01F, 0.10F, "HSL Saturation", "%", 100.0F, false};
    case ColorChannel::HslLightness:
      return {0.0F, 1.0F, 0.01F, 0.10F, "HSL Lightness", "%", 100.0F, false};
    case ColorChannel::OklchLightness:
      return {0.0F, 1.0F, 0.01F, 0.10F, "OKLCH Lightness", "%", 100.0F, false};
    case ColorChannel::OklchChroma:
      return {0.0F, kOklchMaxDisplayChroma, 0.005F, 0.03F, "OKLCH Chroma", "", 1.0F, false};
    case ColorChannel::OklchHue:
      return {0.0F, 359.99F, 1.0F, 15.0F, "OKLCH Hue", " deg", 1.0F, false};
  }
  return {};
}

float ReadChannelValue(Color color, ColorChannel channel, float preserve_hue) noexcept {
  const Color c = ClampColor(color);
  switch (channel) {
    case ColorChannel::Red:
      return c.red;
    case ColorChannel::Green:
      return c.green;
    case ColorChannel::Blue:
      return c.blue;
    case ColorChannel::Alpha:
      return c.alpha;
    case ColorChannel::Hue:
      return ToHsv(c, preserve_hue).h;
    case ColorChannel::HsvSaturation:
      return ToHsv(c, preserve_hue).s;
    case ColorChannel::HsvValue:
      return ToHsv(c, preserve_hue).v;
    case ColorChannel::HslSaturation:
      return ToHsl(c, preserve_hue).s;
    case ColorChannel::HslLightness:
      return ToHsl(c, preserve_hue).l;
    case ColorChannel::OklchLightness:
      return ToOklch(c, preserve_hue).l;
    case ColorChannel::OklchChroma:
      return std::clamp(ToOklch(c, preserve_hue).c, 0.0F, kOklchMaxDisplayChroma);
    case ColorChannel::OklchHue:
      return ToOklch(c, preserve_hue).h;
  }
  return 0.0F;
}

Color WriteChannelValue(Color color, ColorChannel channel, float value, float preserve_hue) noexcept {
  Color c = ClampColor(color);
  switch (channel) {
    case ColorChannel::Red:
      c.red = std::clamp(value, 0.0F, 1.0F);
      return c;
    case ColorChannel::Green:
      c.green = std::clamp(value, 0.0F, 1.0F);
      return c;
    case ColorChannel::Blue:
      c.blue = std::clamp(value, 0.0F, 1.0F);
      return c;
    case ColorChannel::Alpha:
      c.alpha = std::clamp(value, 0.0F, 1.0F);
      return c;
    case ColorChannel::Hue: {
      HsvColor hsv = ToHsv(c, preserve_hue);
      hsv.h = NormalizeHue(value);
      return FromHsv(hsv);
    }
    case ColorChannel::HsvSaturation: {
      HsvColor hsv = ToHsv(c, preserve_hue);
      hsv.s = std::clamp(value, 0.0F, 1.0F);
      return FromHsv(hsv);
    }
    case ColorChannel::HsvValue: {
      HsvColor hsv = ToHsv(c, preserve_hue);
      hsv.v = std::clamp(value, 0.0F, 1.0F);
      return FromHsv(hsv);
    }
    case ColorChannel::HslSaturation: {
      HslColor hsl = ToHsl(c, preserve_hue);
      hsl.s = std::clamp(value, 0.0F, 1.0F);
      return FromHsl(hsl);
    }
    case ColorChannel::HslLightness: {
      HslColor hsl = ToHsl(c, preserve_hue);
      hsl.l = std::clamp(value, 0.0F, 1.0F);
      return FromHsl(hsl);
    }
    case ColorChannel::OklchLightness: {
      OklchColor lch = ToOklch(c, preserve_hue);
      lch.l = std::clamp(value, 0.0F, 1.0F);
      return FromOklch(lch);
    }
    case ColorChannel::OklchChroma: {
      OklchColor lch = ToOklch(c, preserve_hue);
      lch.c = std::clamp(value, 0.0F, kOklchMaxDisplayChroma);
      return FromOklch(lch);
    }
    case ColorChannel::OklchHue: {
      OklchColor lch = ToOklch(c, preserve_hue);
      lch.h = NormalizeHue(value);
      return FromOklch(lch);
    }
  }
  return c;
}

LinearGradient BuildChannelGradient(Color color, ColorChannel channel, float preserve_hue, Axis axis) {
  const ChannelRangeSpec range = DescribeChannel(channel);
  LinearGradient gradient;
  if (axis == Axis::Horizontal) {
    gradient.start = Point{0.0F, 0.5F};
    gradient.end = Point{1.0F, 0.5F};
  } else {
    gradient.start = Point{0.5F, 1.0F};
    gradient.end = Point{0.5F, 0.0F};
  }

  constexpr int kStopCount = 10;
  gradient.stops.reserve(static_cast<std::size_t>(kStopCount) + 1);
  for (int i = 0; i <= kStopCount; ++i) {
    const float t = static_cast<float>(i) / static_cast<float>(kStopCount);
    const float v = range.min_value + t * (range.max_value - range.min_value);
    Color stop_color = WriteChannelValue(color, channel, v, preserve_hue);
    if (channel != ColorChannel::Alpha) {
      stop_color.alpha = 1.0F;
    }
    gradient.stops.push_back(GradientStop{.offset = t, .color = stop_color});
  }
  return gradient;
}

struct ColorChannelSliderModifier {
  class Extension;

  Color color;
  ColorChannel channel = ColorChannel::Alpha;
  Axis orientation = Axis::Horizontal;
  float preserve_hue = 0.0F;
  StringVariant label;
  ColorPickerStyle style;
  FocusRing focus_ring;
  EventEmitter events;
};

class ColorChannelSliderModifier::Extension final : public NodeExtension {
public:
  Extension(ViewNode& node, const ColorChannelSliderModifier& spec) {
    Update(node, spec);
  }

  void Update(ViewNode&, const ColorChannelSliderModifier& spec) {
    spec_ = spec;
    spec_.color = ClampColor(spec_.color);
    spec_.preserve_hue = NormalizeHue(spec_.preserve_hue);
    InvalidatePaint(PaintInvalidation::Both);
    InvalidateSemantics();
  }

  bool HitTest(ViewNode& node, Point local) const override {
    const Rect b = node.Bounds();
    return local.x >= 0.0F && local.y >= 0.0F && local.x <= b.width && local.y <= b.height;
  }

  bool HoverHitTest(ViewNode& node, Point local) const override {
    return HitTest(node, local);
  }

  void OnHover(ViewNode&, const HoverEvent& event) override {
    const bool next = event.type != HoverEventType::Leave;
    if (hovered_ != next) {
      hovered_ = next;
      InvalidatePaint(PaintInvalidation::Foreground);
    }
  }

  void OnFocusChanged(ViewNode&, bool focused, bool) override {
    if (focused_ != focused) {
      focused_ = focused;
      InvalidatePaint(PaintInvalidation::Foreground);
    }
  }

  PointerResult OnPointer(ViewNode& node, const PointerEvent& event) override {
    const ChannelRangeSpec range = DescribeChannel(spec_.channel);
    const Rect outer{0.0F, 0.0F, node.Bounds().width, node.Bounds().height};
    const Rect track = ComputeCenteredTrackRect(outer, spec_.orientation, spec_.style.slider_thickness,
                                                spec_.style.slider_thumb_radius);
    const auto color_at = [&](Point local) -> Color {
      const float frac = PointerToTrackFraction(track, spec_.orientation, local, true);
      const float val = range.min_value + frac * (range.max_value - range.min_value);
      return WriteChannelValue(spec_.color, spec_.channel, val, spec_.preserve_hue);
    };

    if (event.type == PointerEventType::Down && event.changed_button == PointerButton::Primary) {
      dragging_ = true;
      drag_pointer_id_ = event.pointer_id;
      const Color next = color_at(event.position);
      InvalidatePaint(PaintInvalidation::Foreground);
      spec_.events.Emit<ColorPickerEvents::Started>(spec_.color);
      spec_.events.Emit<ColorPickerEvents::Changed>(next);
      return PointerResult::Capture;
    }

    if (!dragging_ || event.pointer_id != drag_pointer_id_) {
      return PointerResult::Ignored;
    }

    if (event.type == PointerEventType::Move) {
      spec_.events.Emit<ColorPickerEvents::Changed>(color_at(event.position));
      return PointerResult::Capture;
    }

    if (event.type == PointerEventType::Up) {
      const Color next = color_at(event.position);
      dragging_ = false;
      InvalidatePaint(PaintInvalidation::Foreground);
      spec_.events.Emit<ColorPickerEvents::Changed>(next);
      spec_.events.Emit<ColorPickerEvents::Committed>(next);
      return PointerResult::Handled;
    }

    if (event.type == PointerEventType::Cancel) {
      dragging_ = false;
      InvalidatePaint(PaintInvalidation::Foreground);
      spec_.events.Emit<ColorPickerEvents::Canceled>();
      return PointerResult::Handled;
    }

    return PointerResult::Ignored;
  }

  bool OnKey(ViewNode&, const KeyEvent& event) override {
    if (event.type != KeyEventType::Down) {
      return false;
    }
    const ChannelRangeSpec range = DescribeChannel(spec_.channel);
    const float current = ReadChannelValue(spec_.color, spec_.channel, spec_.preserve_hue);
    const float step = event.modifiers.shift ? range.large_step : range.small_step;
    float next_val = current;
    bool handled = true;

    switch (event.key) {
      case Key::ArrowLeft:
      case Key::ArrowDown:
        next_val = std::clamp(current - step, range.min_value, range.max_value);
        break;
      case Key::ArrowRight:
      case Key::ArrowUp:
        next_val = std::clamp(current + step, range.min_value, range.max_value);
        break;
      case Key::PageDown:
        next_val = std::clamp(current - range.large_step, range.min_value, range.max_value);
        break;
      case Key::PageUp:
        next_val = std::clamp(current + range.large_step, range.min_value, range.max_value);
        break;
      case Key::Home:
        next_val = range.min_value;
        break;
      case Key::End:
        next_val = range.max_value;
        break;
      default:
        handled = false;
        break;
    }

    if (!handled) {
      return false;
    }

    const Color next = WriteChannelValue(spec_.color, spec_.channel, next_val, spec_.preserve_hue);
    spec_.events.Emit<ColorPickerEvents::Started>(spec_.color);
    spec_.events.Emit<ColorPickerEvents::Changed>(next);
    spec_.events.Emit<ColorPickerEvents::Committed>(next);
    return true;
  }

  void BuildSemantics(SemanticBuilder& builder) const override {
    const ChannelRangeSpec range = DescribeChannel(spec_.channel);
    const float current = ReadChannelValue(spec_.color, spec_.channel, spec_.preserve_hue);
    const double scaled_min = static_cast<double>(range.min_value * range.display_scale);
    const double scaled_max = static_cast<double>(range.max_value * range.display_scale);
    const double scaled_cur = static_cast<double>(current * range.display_scale);
    const double scaled_step = static_cast<double>(range.small_step * range.display_scale);

    const std::string text = std::to_string(static_cast<int>(std::lround(scaled_cur))) + range.unit_suffix;
    builder.SetOwner(Semantics{
        .role = SemanticRole::Slider,
        .label = spec_.label,
        .value = text,
        .range = SemanticRange{
            .minimum = scaled_min,
            .maximum = scaled_max,
            .current = std::clamp(scaled_cur, scaled_min, scaled_max),
            .step = scaled_step > 0.0 ? std::optional<double>{scaled_step} : std::nullopt,
        },
    });
    builder.AddAction(0, SemanticActionKind::Increment);
    builder.AddAction(0, SemanticActionKind::Decrement);
    builder.AddAction(0, SemanticActionKind::SetValue);
  }

  bool OnSemanticAction(std::uint64_t local_id, const SemanticAction& action) override {
    if (local_id != 0) {
      return false;
    }
    const ChannelRangeSpec range = DescribeChannel(spec_.channel);
    float current = ReadChannelValue(spec_.color, spec_.channel, spec_.preserve_hue);
    if (action.kind == SemanticActionKind::Increment) {
      current = std::clamp(current + range.small_step * 5.0F, range.min_value, range.max_value);
    } else if (action.kind == SemanticActionKind::Decrement) {
      current = std::clamp(current - range.small_step * 5.0F, range.min_value, range.max_value);
    } else if (action.kind == SemanticActionKind::SetValue) {
      const auto* target = std::get_if<double>(&action.value);
      if (target == nullptr || !std::isfinite(*target)) {
        return false;
      }
      const float unscaled = range.display_scale > 0.0F ? static_cast<float>(*target / range.display_scale) : 0.0F;
      current = std::clamp(unscaled, range.min_value, range.max_value);
    } else {
      return false;
    }

    const Color next = WriteChannelValue(spec_.color, spec_.channel, current, spec_.preserve_hue);
    spec_.events.Emit<ColorPickerEvents::Started>(spec_.color);
    spec_.events.Emit<ColorPickerEvents::Changed>(next);
    spec_.events.Emit<ColorPickerEvents::Committed>(next);
    return true;
  }

  void PaintBehindContent(const ViewNode& node, PaintContext& paint) const override {
    const Rect outer{0.0F, 0.0F, node.Bounds().width, node.Bounds().height};
    if (outer.width <= 0.0F || outer.height <= 0.0F) {
      return;
    }
    const ChannelRangeSpec range = DescribeChannel(spec_.channel);
    const Rect track = ComputeCenteredTrackRect(outer, spec_.orientation, spec_.style.slider_thickness,
                                                spec_.style.slider_thumb_radius);
    const float radius = std::min(spec_.style.slider_corner_radius, std::min(track.width, track.height) * 0.5F);
    if (range.needs_checkerboard) {
      PaintCheckerboard(paint, track, spec_.style.checker_light, spec_.style.checker_dark,
                        spec_.style.checker_cell_size, radius);
    }
    paint.DrawRect(track, BuildChannelGradient(spec_.color, spec_.channel, spec_.preserve_hue, spec_.orientation),
                   CornerRadii{radius});
    paint.DrawBorder(track, spec_.style.slider_border, StrokeStyle{.width = 1.0F}, CornerRadii{radius});
  }

  void PaintAboveContent(const ViewNode& node, PaintContext& paint) const override {
    const Rect outer{0.0F, 0.0F, node.Bounds().width, node.Bounds().height};
    if (outer.width <= 0.0F || outer.height <= 0.0F) {
      return;
    }
    const ChannelRangeSpec range = DescribeChannel(spec_.channel);
    const Rect track = ComputeCenteredTrackRect(outer, spec_.orientation, spec_.style.slider_thickness,
                                                spec_.style.slider_thumb_radius);
    const float current = ReadChannelValue(spec_.color, spec_.channel, spec_.preserve_hue);
    const float span = std::max(1e-6F, range.max_value - range.min_value);
    const float fraction = std::clamp((current - range.min_value) / span, 0.0F, 1.0F);
    const Point center = TrackFractionToCenter(track, spec_.orientation, fraction, true);
    const Color fill = spec_.channel == ColorChannel::Alpha
                           ? spec_.color
                           : Color{spec_.color.red, spec_.color.green, spec_.color.blue, 1.0F};
    PaintTrackThumb(paint, center, spec_.style.slider_thumb_radius, fill, hovered_, dragging_, focused_,
                    spec_.focus_ring);
  }

private:
  ColorChannelSliderModifier spec_;
  bool hovered_ = false;
  bool dragging_ = false;
  std::int64_t drag_pointer_id_ = 0;
  bool focused_ = false;
};

[[huxerui::composable]] View BuildAlphaSlider(std::shared_ptr<AlphaSliderConfig> config) {
  const ThemeSpec& theme = UseTheme();
  const ColorPickerStyle style = ResolveEffectiveStyle(theme, UseEnvironment<ColorPickerStyle>(), config->explicit_style);
  const FocusRing focus_ring = ResolveEffectiveFocusRing(theme, style);
  const EventEmitter events = UseEvents();
  const float cross = std::max(kMinInteractiveTrackExtent, style.slider_thumb_radius * 2.0F + 6.0F);
  const Frame frame = config->orientation == Axis::Horizontal
                          ? Frame{.height = cross, .min_width = 96.0F}
                          : Frame{.width = cross, .min_height = 96.0F};

  return Canvas([](PaintContext&, Size) {})
      .With(frame,
            Focusable(true),
            PointerCursor(PointerCursorKind::Hand),
            ColorChannelSliderModifier{
                .color = config->color,
                .channel = ColorChannel::Alpha,
                .orientation = config->orientation,
                .preserve_hue = 0.0F,
                .label = config->label,
                .style = style,
                .focus_ring = focus_ring,
                .events = events,
            });
}

[[huxerui::composable]] View BuildChannelSlider(std::shared_ptr<ChannelSliderConfig> config) {
  const ThemeSpec& theme = UseTheme();
  const ColorPickerStyle style = ResolveEffectiveStyle(theme, UseEnvironment<ColorPickerStyle>(), config->explicit_style);
  const FocusRing focus_ring = ResolveEffectiveFocusRing(theme, style);
  const EventEmitter events = UseEvents();
  const ChannelRangeSpec range = DescribeChannel(config->channel);
  const float cross = std::max(kMinInteractiveTrackExtent, style.slider_thumb_radius * 2.0F + 6.0F);
  const Frame frame = config->orientation == Axis::Horizontal
                          ? Frame{.height = cross, .min_width = 96.0F}
                          : Frame{.width = cross, .min_height = 96.0F};

  return Canvas([](PaintContext&, Size) {})
      .With(frame,
            Focusable(true),
            PointerCursor(PointerCursorKind::Hand),
            ColorChannelSliderModifier{
                .color = config->color,
                .channel = config->channel,
                .orientation = config->orientation,
                .preserve_hue = config->preserve_hue,
                .label = config->label ? *config->label : StringVariant(range.default_label),
                .style = style,
                .focus_ring = focus_ring,
                .events = events,
            });
}

[[huxerui::composable]] View BuildColorSwatch(std::shared_ptr<SwatchConfig> config) {
  const ThemeSpec& theme = UseTheme();
  const ColorPickerStyle style = ResolveEffectiveStyle(theme, UseEnvironment<ColorPickerStyle>(), config->explicit_style);
  const float extent = config->size.value_or(style.swatch_size);
  const Color color = ClampColor(config->color);
  const std::optional<Color> reference =
      config->reference_color ? std::optional<Color>{ClampColor(*config->reference_color)} : std::nullopt;
  const bool selected = config->selected;
  const bool circle = config->circle;

  return Canvas([color, reference, selected, circle, style](PaintContext& paint, Size size) {
           const Rect bounds{0.0F, 0.0F, size.width, size.height};
           if (bounds.width <= 0.0F || bounds.height <= 0.0F) {
             return;
           }
           const float radius = circle ? (std::min(bounds.width, bounds.height) * 0.5F) : style.swatch_corner_radius;
           PaintCheckerboard(paint, bounds, style.checker_light, style.checker_dark, style.checker_cell_size, radius);

           paint.PushClip(bounds, CornerRadii{radius});
           if (reference.has_value()) {
             const float half_w = bounds.width * 0.5F;
             paint.DrawRect(Rect{bounds.x, bounds.y, half_w, bounds.height}, *reference);
             paint.DrawRect(Rect{bounds.x + half_w, bounds.y, bounds.width - half_w, bounds.height}, color);
           } else {
             paint.DrawRect(bounds, color);
           }
           paint.PopClip();

           paint.DrawBorder(bounds, style.swatch_border, StrokeStyle{.width = 1.0F}, CornerRadii{radius});
           if (selected) {
             paint.DrawBorder(bounds, style.swatch_selected_ring, StrokeStyle{.width = 2.0F}, CornerRadii{radius});
             if (!reference.has_value()) {
               const Color blended{
                   color.red * color.alpha + style.checker_light.red * (1.0F - color.alpha),
                   color.green * color.alpha + style.checker_light.green * (1.0F - color.alpha),
                   color.blue * color.alpha + style.checker_light.blue * (1.0F - color.alpha),
                   1.0F,
               };
               PaintCheckmark(paint, bounds, PickContrastingColor(blended));
             }
           }
         })
      .With(Frame{.width = extent, .height = extent});
}

struct SwatchesGridModifier {
  class Extension;

  SwatchesConfig config;
  ColorPickerStyle style;
  FocusRing focus_ring;
  EventEmitter events;
};

class SwatchesGridModifier::Extension final : public NodeExtension {
public:
  Extension(ViewNode& node, const SwatchesGridModifier& spec) {
    Update(node, spec);
  }

  void Update(ViewNode&, const SwatchesGridModifier& spec) {
    spec_ = spec;
    if (active_index_ >= spec_.config.items.size()) {
      active_index_ = 0;
    }
    InvalidatePaint(PaintInvalidation::Both);
    InvalidateSemantics();
  }

  bool HitTest(ViewNode& node, Point local) const override {
    const Rect b = node.Bounds();
    return local.x >= 0.0F && local.y >= 0.0F && local.x <= b.width && local.y <= b.height;
  }

  bool HoverHitTest(ViewNode& node, Point local) const override {
    return HitTest(node, local);
  }

  void OnHover(ViewNode& node, const HoverEvent& event) override {
    std::optional<std::size_t> next;
    if (event.type != HoverEventType::Leave) {
      next = HitCell(node.Bounds().width, event.position);
    }
    if (hovered_index_ != next) {
      hovered_index_ = next;
      InvalidatePaint(PaintInvalidation::Foreground);
    }
  }

  void OnFocusChanged(ViewNode&, bool focused, bool) override {
    if (focused_ != focused) {
      focused_ = focused;
      InvalidatePaint(PaintInvalidation::Foreground);
      InvalidateSemantics();
    }
  }

  PointerResult OnPointer(ViewNode& node, const PointerEvent& event) override {
    if (event.type == PointerEventType::Down && event.changed_button == PointerButton::Primary) {
      const auto hit = HitCell(node.Bounds().width, event.position);
      if (!hit.has_value()) {
        return PointerResult::Ignored;
      }
      pressed_index_ = hit;
      active_index_ = *hit;
      drag_pointer_id_ = event.pointer_id;
      InvalidatePaint(PaintInvalidation::Foreground);
      return PointerResult::Capture;
    }

    if (!pressed_index_.has_value() || event.pointer_id != drag_pointer_id_) {
      return PointerResult::Ignored;
    }

    if (event.type == PointerEventType::Up) {
      const std::size_t pressed = *pressed_index_;
      pressed_index_.reset();
      const auto hit = HitCell(node.Bounds().width, event.position);
      InvalidatePaint(PaintInvalidation::Foreground);
      if (hit.has_value() && *hit == pressed && pressed < spec_.config.items.size()) {
        SelectIndex(pressed);
      }
      return PointerResult::Handled;
    }

    if (event.type == PointerEventType::Cancel) {
      pressed_index_.reset();
      InvalidatePaint(PaintInvalidation::Foreground);
      return PointerResult::Handled;
    }

    return PointerResult::Capture;
  }

  bool OnKey(ViewNode& node, const KeyEvent& event) override {
    if (event.type != KeyEventType::Down || spec_.config.items.empty()) {
      return false;
    }
    const std::size_t count = spec_.config.items.size();
    const std::size_t cols = ResolveColumns(node.Bounds().width);
    std::size_t next = active_index_;
    bool moved = false;

    switch (event.key) {
      case Key::ArrowLeft:
        if (next > 0) {
          --next;
        }
        moved = true;
        break;
      case Key::ArrowRight:
        if (next + 1 < count) {
          ++next;
        }
        moved = true;
        break;
      case Key::ArrowUp:
        if (next >= cols) {
          next -= cols;
        }
        moved = true;
        break;
      case Key::ArrowDown:
        if (next + cols < count) {
          next += cols;
        }
        moved = true;
        break;
      case Key::Home:
        next = 0;
        moved = true;
        break;
      case Key::End:
        next = count - 1;
        moved = true;
        break;
      case Key::Enter:
      case Key::NumpadEnter:
      case Key::Space:
        SelectIndex(active_index_);
        return true;
      default:
        return false;
    }

    if (moved) {
      active_index_ = next;
      InvalidatePaint(PaintInvalidation::Foreground);
      InvalidateSemantics();
      return true;
    }
    return false;
  }

  void BuildSemantics(SemanticBuilder& builder) const override {
    const std::size_t count = spec_.config.items.size();
    const std::size_t cols = ResolveColumns(last_width_);
    const std::size_t rows = count == 0 ? 0 : ((count + cols - 1) / cols);

    builder.SetOwner(Semantics{
        .role = SemanticRole::Grid,
        .label = spec_.config.label,
        .collection = SemanticCollection{.item_count = count, .row_count = rows, .column_count = cols},
    });

    for (std::size_t i = 0; i < count; ++i) {
      const SwatchItem& item = spec_.config.items[i];
      const Rect cell = CellRect(cols, i, last_width_);
      const bool selected = spec_.config.selected.has_value() && ColorsApproximatelyEqual(item.color, *spec_.config.selected);
      const std::string fallback_hex = FormatHex(item.color);
      const StringVariant cell_label = (item.label == StringVariant{}) ? StringVariant(fallback_hex) : item.label;

      const std::uint64_t child_id = static_cast<std::uint64_t>(i + 1);
      builder.AddChild(child_id, cell,
                       Semantics{
                           .role = SemanticRole::GridCell,
                           .label = cell_label,
                           .value = fallback_hex,
                           .selected = selected,
                           .collection_item = SemanticCollectionItem{
                               .index = i,
                               .row_index = i / cols,
                               .column_index = i % cols,
                           },
                       },
                       true, 0);
      builder.AddAction(child_id, SemanticActionKind::Activate);
      builder.AddAction(child_id, SemanticActionKind::SetSelected);
    }

    if (focused_ && count > 0) {
      builder.SetActiveChild(static_cast<std::uint64_t>(active_index_ + 1));
    }
  }

  bool OnSemanticAction(std::uint64_t local_id, const SemanticAction& action) override {
    if (local_id == 0 || local_id > spec_.config.items.size()) {
      return false;
    }
    if (action.kind == SemanticActionKind::Activate || action.kind == SemanticActionKind::SetSelected) {
      const std::size_t idx = static_cast<std::size_t>(local_id - 1);
      active_index_ = idx;
      SelectIndex(idx);
      return true;
    }
    return false;
  }

  void PaintBehindContent(const ViewNode& node, PaintContext& paint) const override {
    last_width_ = node.Bounds().width;
    const std::size_t count = spec_.config.items.size();
    if (count == 0) {
      return;
    }
    const std::size_t cols = ResolveColumns(last_width_);
    const float cell_size = CellSize();
    const float radius = spec_.config.circle ? (cell_size * 0.5F) : spec_.style.swatch_corner_radius;

    for (std::size_t i = 0; i < count; ++i) {
      const Color c = ClampColor(spec_.config.items[i].color);
      const Rect cell = CellRect(cols, i, last_width_);
      PaintCheckerboard(paint, cell, spec_.style.checker_light, spec_.style.checker_dark,
                        spec_.style.checker_cell_size, radius);
      paint.DrawRect(cell, c, CornerRadii{radius});
      paint.DrawBorder(cell, spec_.style.swatch_border, StrokeStyle{.width = 1.0F}, CornerRadii{radius});
    }
  }

  void PaintAboveContent(const ViewNode& node, PaintContext& paint) const override {
    last_width_ = node.Bounds().width;
    const std::size_t count = spec_.config.items.size();
    if (count == 0) {
      return;
    }
    const std::size_t cols = ResolveColumns(last_width_);
    const float cell_size = CellSize();
    const float radius = spec_.config.circle ? (cell_size * 0.5F) : spec_.style.swatch_corner_radius;

    for (std::size_t i = 0; i < count; ++i) {
      const Color c = ClampColor(spec_.config.items[i].color);
      const Rect cell = CellRect(cols, i, last_width_);
      const bool selected = spec_.config.selected.has_value() && ColorsApproximatelyEqual(c, *spec_.config.selected);
      const bool hovered = hovered_index_.has_value() && *hovered_index_ == i;

      if (selected) {
        paint.DrawBorder(cell, spec_.style.swatch_selected_ring, StrokeStyle{.width = 2.0F}, CornerRadii{radius});
        const Color blended{
            c.red * c.alpha + spec_.style.checker_light.red * (1.0F - c.alpha),
            c.green * c.alpha + spec_.style.checker_light.green * (1.0F - c.alpha),
            c.blue * c.alpha + spec_.style.checker_light.blue * (1.0F - c.alpha),
            1.0F,
        };
        PaintCheckmark(paint, cell, PickContrastingColor(blended));
      } else if (hovered) {
        paint.DrawBorder(cell, spec_.style.swatch_selected_ring, StrokeStyle{.width = 1.5F}, CornerRadii{radius});
      }

      if (focused_ && i == active_index_ && spec_.focus_ring.width > 0.0F) {
        const float outset = spec_.focus_ring.offset;
        const Rect ring_rect{
            cell.x - outset,
            cell.y - outset,
            cell.width + outset * 2.0F,
            cell.height + outset * 2.0F,
        };
        paint.DrawBorder(ring_rect, spec_.focus_ring.color, StrokeStyle{.width = spec_.focus_ring.width},
                         CornerRadii{radius + outset});
      }
    }
  }

private:
  float CellSize() const noexcept {
    return spec_.config.swatch_size.value_or(spec_.style.swatch_size);
  }

  std::size_t ResolveColumns(float available_width) const noexcept {
    if (spec_.config.columns > 0) {
      return spec_.config.columns;
    }
    const float size = CellSize();
    const float spacing = std::max(0.0F, spec_.style.swatch_spacing);
    if (available_width <= 0.0F) {
      return std::max<std::size_t>(1, std::min<std::size_t>(8, spec_.config.items.size()));
    }
    const float raw = std::floor((available_width + spacing) / std::max(1.0F, size + spacing));
    return std::max<std::size_t>(1, static_cast<std::size_t>(raw));
  }

  Rect CellRect(std::size_t cols, std::size_t index, float available_width = 0.0F) const noexcept {
    const float size = CellSize();
    const float base_spacing = std::max(0.0F, spec_.style.swatch_spacing);
    float col_spacing = base_spacing;
    if (spec_.config.columns > 1 && cols > 1 && available_width > 0.0F) {
      const float min_row_width = static_cast<float>(cols) * size + static_cast<float>(cols - 1) * base_spacing;
      if (available_width > min_row_width) {
        col_spacing = (available_width - static_cast<float>(cols) * size) / static_cast<float>(cols - 1);
      }
    }
    const std::size_t row = index / cols;
    const std::size_t col = index % cols;
    return Rect{
        static_cast<float>(col) * (size + col_spacing),
        static_cast<float>(row) * (size + base_spacing),
        size,
        size,
    };
  }

  std::optional<std::size_t> HitCell(float available_width, Point local) const noexcept {
    const std::size_t count = spec_.config.items.size();
    const std::size_t cols = ResolveColumns(available_width);
    for (std::size_t i = 0; i < count; ++i) {
      const Rect r = CellRect(cols, i, available_width);
      if (local.x >= r.x && local.y >= r.y && local.x <= r.x + r.width && local.y <= r.y + r.height) {
        return i;
      }
    }
    return std::nullopt;
  }

  void SelectIndex(std::size_t index) {
    if (index >= spec_.config.items.size()) {
      return;
    }
    const Color chosen = ClampColor(spec_.config.items[index].color);
    spec_.events.Emit<ColorPickerEvents::Changed>(chosen);
    spec_.events.Emit<ColorPickerEvents::Committed>(chosen);
  }

  SwatchesGridModifier spec_;
  std::size_t active_index_ = 0;
  std::optional<std::size_t> hovered_index_{};
  std::optional<std::size_t> pressed_index_{};
  std::int64_t drag_pointer_id_ = 0;
  bool focused_ = false;
  mutable float last_width_ = 0.0F;
};

[[huxerui::composable]] View BuildColorSwatches(std::shared_ptr<SwatchesConfig> config) {
  const ThemeSpec& theme = UseTheme();
  const ColorPickerStyle style = ResolveEffectiveStyle(theme, UseEnvironment<ColorPickerStyle>(), config->explicit_style);
  const FocusRing focus_ring = ResolveEffectiveFocusRing(theme, style);
  const EventEmitter events = UseEvents();

  const float cell_size = config->swatch_size.value_or(style.swatch_size);
  const float spacing = std::max(0.0F, style.swatch_spacing);
  const std::size_t count = config->items.size();
  const std::size_t cols = config->columns > 0 ? config->columns : std::max<std::size_t>(1, std::min<std::size_t>(8, count));
  const std::size_t rows = count == 0 ? 0 : ((count + cols - 1) / cols);
  const float height = rows == 0 ? 0.0F : (static_cast<float>(rows) * cell_size + static_cast<float>(rows - 1) * spacing);
  const float min_width =
      config->columns > 0 ? (static_cast<float>(cols) * cell_size + static_cast<float>(cols - 1) * spacing) : cell_size;

  return Canvas([](PaintContext&, Size) {})
      .With(Frame{.min_width = min_width, .min_height = height},
            Focusable(!config->items.empty()),
            PointerCursor(PointerCursorKind::Hand),
            SwatchesGridModifier{
                .config = *config,
                .style = style,
                .focus_ring = focus_ring,
                .events = events,
            });
}

struct InputDraftRecord {
  TextEditingValue editing{};
  Color synced_color{};
  ColorFormat synced_format = ColorFormat::Hex;
  bool synced_show_alpha = true;
  bool initialized = false;
  bool focused = false;
  bool invalid = false;

  bool operator==(const InputDraftRecord&) const = default;
};

[[huxerui::composable]] View BuildColorInput(std::shared_ptr<InputConfig> config) {
  const ThemeSpec& theme = UseTheme();
  const ColorPickerStyle style = ResolveEffectiveStyle(theme, UseEnvironment<ColorPickerStyle>(), config->explicit_style);
  const EventEmitter events = UseEvents();

  const Color controlled = ClampColor(config->value);
  const std::vector<ColorFormat>& formats = config->available_formats;
  const auto local_format = UseState(formats.front());
  const ColorFormat active_format = config->controlled_format.value_or(local_format.Get());
  const FormatOptions fmt_options{
      .alpha = config->show_alpha ? AlphaDisplayMode::Auto : AlphaDisplayMode::Never,
      .uppercase_hex = true,
      .include_hash_prefix = true,
  };
  const std::string canonical = FormatColor(controlled, active_format, fmt_options);

  const auto draft = UseState(InputDraftRecord{});
  const InputDraftRecord current = draft.Get();
  const bool needs_sync = !current.initialized ||
                          (!current.focused && (!ColorsApproximatelyEqual(current.synced_color, controlled) ||
                                                current.synced_format != active_format ||
                                                current.synced_show_alpha != config->show_alpha));

  TextEditingValue displayed_value = needs_sync ? TextEditingValue{.text = canonical} : current.editing;
  const bool show_invalid = !needs_sync && current.invalid;
  const bool show_alpha = config->show_alpha;

  const auto apply_parsed_color = [show_alpha](Color parsed) -> Color {
    Color clamped = ClampColor(parsed);
    if (!show_alpha) {
      clamped.alpha = 1.0F;
    }
    return clamped;
  };

  View field =
      TextField(displayed_value)
          .Variant(TextFieldVariant::Outlined)
          .Label(config->label)
          .Placeholder(canonical)
          .Validation(show_invalid ? ValidationResult::Invalid("Invalid color") : ValidationResult::None())
          .OnChanged([draft, controlled, active_format, show_alpha, apply_parsed_color, events](
                         const TextEditingValue& next_value) {
            InputDraftRecord updated = draft.Get();
            updated.initialized = true;
            updated.editing = next_value;
            updated.synced_format = active_format;
            updated.synced_show_alpha = show_alpha;
            if (const auto parsed = ParseColor(next_value.text)) {
              const Color candidate = apply_parsed_color(parsed->color);
              updated.invalid = false;
              updated.synced_color = candidate;
              draft = std::move(updated);
              events.Emit<ColorPickerEvents::Changed>(candidate);
            } else {
              updated.synced_color = controlled;
              draft = std::move(updated);
            }
          })
          .OnSubmitted([draft, controlled, active_format, show_alpha, apply_parsed_color, events]() {
            InputDraftRecord updated = draft.Get();
            const std::string text = updated.initialized ? updated.editing.text : "";
            if (const auto parsed = ParseColor(text)) {
              const Color committed = apply_parsed_color(parsed->color);
              updated.invalid = false;
              updated.synced_color = committed;
              updated.synced_format = active_format;
              updated.synced_show_alpha = show_alpha;
              draft = std::move(updated);
              events.Emit<ColorPickerEvents::Changed>(committed);
              events.Emit<ColorPickerEvents::Committed>(committed);
            } else if (!text.empty()) {
              updated.invalid = true;
              updated.synced_color = controlled;
              draft = std::move(updated);
            }
          })
          .On<ViewEvents::FocusChanged>(
              [draft, controlled, active_format, show_alpha, canonical, apply_parsed_color, events](bool focused) {
                InputDraftRecord updated = draft.Get();
                updated.initialized = true;
                updated.focused = focused;
                if (focused && updated.editing.text.empty()) {
                  updated.editing.text = canonical;
                }
                if (!focused) {
                  if (const auto parsed = ParseColor(updated.editing.text)) {
                    const Color committed = apply_parsed_color(parsed->color);
                    updated.invalid = false;
                    updated.synced_color = committed;
                    updated.editing.text = FormatColor(
                        committed, active_format,
                        FormatOptions{.alpha = show_alpha ? AlphaDisplayMode::Auto : AlphaDisplayMode::Never});
                    draft = std::move(updated);
                    if (!ColorsApproximatelyEqual(committed, controlled)) {
                      events.Emit<ColorPickerEvents::Committed>(committed);
                    }
                  } else {
                    updated.invalid = true;
                    draft = std::move(updated);
                  }
                } else {
                  draft = std::move(updated);
                }
              })
          .On<ViewEvents::KeyDown>([draft, controlled, active_format, show_alpha, canonical, events](const KeyEvent& ev) {
            if (ev.type == KeyEventType::Down && ev.key == Key::Escape) {
              draft = InputDraftRecord{
                  .editing = TextEditingValue{.text = canonical},
                  .synced_color = controlled,
                  .synced_format = active_format,
                  .synced_show_alpha = show_alpha,
                  .initialized = true,
                  .focused = true,
                  .invalid = false,
              };
              events.Emit<ColorPickerEvents::Canceled>();
              return true;
            }
            return false;
          })
          .With(Grow());

  TextFieldStyle field_style = UseEnvironment<TextFieldStyle>();
  field_style.variant = TextFieldVariant::Outlined;
  [](auto& field) {
    if constexpr (requires { field.label_placement; }) {
      field.label_placement = decltype(field.label_placement)::Hidden;
    } else {
      field.show_label = false;
    }
  }(field_style);
  field_style.outlined.minimum_height = 36.0F;
  field_style.padding = EdgeInsets::Symmetric(10.0F, 6.0F);
  field_style.text_style = style.value_style;

  if (formats.size() <= 1) {
    return ProvideEnvironment(field_style, std::move(field));
  }

  ButtonStyle format_btn_style = ButtonStyle::Default();
  auto& surface = [](auto& button) -> auto& {
    if constexpr (requires { button.normal; }) return button.normal;
    else return button;
  }(format_btn_style);
  surface.background = theme.colors.surface_container_highest;
  format_btn_style.label_style = style.label_style;
  format_btn_style.padding = EdgeInsets::Symmetric(10.0F, 8.0F);
  format_btn_style.minimum_height = 36.0F;
  format_btn_style.minimum_width = 58.0F;
  surface.corner_radii = CornerRadii{6.0F};

  View format_button =
      Button(FormatFormatTag(active_format))
          .OnClick([formats, active_format, local_format, controlled = config->controlled_format.has_value(), draft,
                    color = controlled, show_alpha, events]() {
            std::size_t idx = 0;
            for (std::size_t i = 0; i < formats.size(); ++i) {
              if (formats[i] == active_format) {
                idx = (i + 1) % formats.size();
                break;
              }
            }
            const ColorFormat next_format = formats[idx];
            if (!controlled) {
              local_format = next_format;
            }
            const std::string formatted = FormatColor(
                color, next_format,
                FormatOptions{.alpha = show_alpha ? AlphaDisplayMode::Auto : AlphaDisplayMode::Never});
            draft = InputDraftRecord{
                .editing = TextEditingValue{.text = formatted},
                .synced_color = color,
                .synced_format = next_format,
                .synced_show_alpha = show_alpha,
                .initialized = true,
                .focused = false,
                .invalid = false,
            };
            events.Emit<ColorPickerEvents::FormatChanged>(next_format);
          })
          .With(Semantics{.role = SemanticRole::Button, .label = "Switch color format"});

  return ProvideEnvironment(
      field_style,
      Row{
          ProvideEnvironment(format_btn_style, std::move(format_button)),
          std::move(field),
      }.With(Spacing(style.control_spacing), CrossAlign(CrossAxisAlignment::Start)));
}

} // namespace
} // namespace detail

ColorArea::ColorArea(std::shared_ptr<detail::AreaConfig> config)
    : huxerui::detail::TypedView<ColorArea>(detail::BuildColorArea(config)), config_(std::move(config)) {}

ColorArea::ColorArea(Color value)
    : ColorArea(std::make_shared<detail::AreaConfig>(detail::AreaConfig{.value = ClampColor(value)})) {}

ColorArea ColorArea::Model(ColorSpaceModel model) && {
  config_->model = model;
  return std::move(*this);
}

ColorArea ColorArea::Hue(float hue_degrees) && {
  config_->explicit_hue = NormalizeHue(hue_degrees);
  return std::move(*this);
}

ColorArea ColorArea::ShowGamutBoundary(bool show) && {
  config_->show_gamut_boundary = show;
  return std::move(*this);
}

ColorArea ColorArea::Style(ColorPickerStyle style) && {
  config_->explicit_style = std::move(style);
  return std::move(*this);
}

ColorArea ColorArea::Label(StringVariant accessible_label) && {
  config_->label = std::move(accessible_label);
  return std::move(*this);
}

HueSlider::HueSlider(std::shared_ptr<detail::HueSliderConfig> config)
    : huxerui::detail::TypedView<HueSlider>(detail::BuildHueSlider(config)), config_(std::move(config)) {}

HueSlider::HueSlider(float hue_degrees)
    : HueSlider(std::make_shared<detail::HueSliderConfig>(detail::HueSliderConfig{.hue = NormalizeHue(hue_degrees)})) {}

HueSlider HueSlider::Orientation(Axis axis) && {
  config_->orientation = axis;
  return std::move(*this);
}

HueSlider HueSlider::Spectrum(ColorSpaceModel model) && {
  config_->spectrum = model;
  return std::move(*this);
}

HueSlider HueSlider::Style(ColorPickerStyle style) && {
  config_->explicit_style = std::move(style);
  return std::move(*this);
}

HueSlider HueSlider::Label(StringVariant accessible_label) && {
  config_->label = std::move(accessible_label);
  return std::move(*this);
}

AlphaSlider::AlphaSlider(std::shared_ptr<detail::AlphaSliderConfig> config)
    : huxerui::detail::TypedView<AlphaSlider>(detail::BuildAlphaSlider(config)), config_(std::move(config)) {}

AlphaSlider::AlphaSlider(Color color)
    : AlphaSlider(std::make_shared<detail::AlphaSliderConfig>(detail::AlphaSliderConfig{.color = ClampColor(color)})) {}

AlphaSlider AlphaSlider::Orientation(Axis axis) && {
  config_->orientation = axis;
  return std::move(*this);
}

AlphaSlider AlphaSlider::Style(ColorPickerStyle style) && {
  config_->explicit_style = std::move(style);
  return std::move(*this);
}

AlphaSlider AlphaSlider::Label(StringVariant accessible_label) && {
  config_->label = std::move(accessible_label);
  return std::move(*this);
}

ColorChannelSlider::ColorChannelSlider(std::shared_ptr<detail::ChannelSliderConfig> config)
    : huxerui::detail::TypedView<ColorChannelSlider>(detail::BuildChannelSlider(config)), config_(std::move(config)) {}

ColorChannelSlider::ColorChannelSlider(Color color, ColorChannel channel)
    : ColorChannelSlider(std::make_shared<detail::ChannelSliderConfig>(
          detail::ChannelSliderConfig{.color = ClampColor(color), .channel = channel})) {}

ColorChannelSlider ColorChannelSlider::Orientation(Axis axis) && {
  config_->orientation = axis;
  return std::move(*this);
}

ColorChannelSlider ColorChannelSlider::PreserveHue(float hue_degrees) && {
  config_->preserve_hue = NormalizeHue(hue_degrees);
  return std::move(*this);
}

ColorChannelSlider ColorChannelSlider::Style(ColorPickerStyle style) && {
  config_->explicit_style = std::move(style);
  return std::move(*this);
}

ColorChannelSlider ColorChannelSlider::Label(StringVariant accessible_label) && {
  config_->label = std::move(accessible_label);
  return std::move(*this);
}

ColorSwatch::ColorSwatch(std::shared_ptr<detail::SwatchConfig> config)
    : huxerui::detail::TypedView<ColorSwatch>(detail::BuildColorSwatch(config)), config_(std::move(config)) {
  const StringVariant label = config_->label ? *config_->label : StringVariant(FormatHex(config_->color));
  SetModifier(huxerui::detail::MakeModifierSpec(Semantics{
      .role = SemanticRole::Image,
      .label = label,
      .value = FormatHex(config_->color),
      .selected = config_->selected ? std::optional<bool>{true} : std::nullopt,
      .descendants = SemanticDescendantPolicy::Exclude,
  }));
}

ColorSwatch::ColorSwatch(Color color)
    : ColorSwatch(std::make_shared<detail::SwatchConfig>(detail::SwatchConfig{.color = ClampColor(color)})) {}

ColorSwatch ColorSwatch::ReferenceColor(std::optional<Color> previous) && {
  config_->reference_color = previous ? std::optional<Color>{ClampColor(*previous)} : std::nullopt;
  return std::move(*this);
}

ColorSwatch ColorSwatch::Selected(bool selected) && {
  config_->selected = selected;
  const StringVariant label = config_->label ? *config_->label : StringVariant(FormatHex(config_->color));
  SetModifier(huxerui::detail::MakeModifierSpec(Semantics{
      .role = SemanticRole::Image,
      .label = label,
      .value = FormatHex(config_->color),
      .selected = config_->selected ? std::optional<bool>{true} : std::nullopt,
      .descendants = SemanticDescendantPolicy::Exclude,
  }));
  return std::move(*this);
}

ColorSwatch ColorSwatch::Size(float size) && {
  if (!std::isfinite(size) || size <= 0.0F) {
    throw std::invalid_argument("ColorSwatch size must be finite and strictly positive");
  }
  config_->size = size;
  return std::move(*this);
}

ColorSwatch ColorSwatch::Circle(bool circle) && {
  config_->circle = circle;
  return std::move(*this);
}

ColorSwatch ColorSwatch::Style(ColorPickerStyle style) && {
  config_->explicit_style = std::move(style);
  return std::move(*this);
}

ColorSwatch ColorSwatch::Label(StringVariant accessible_label) && {
  config_->label = std::move(accessible_label);
  SetModifier(huxerui::detail::MakeModifierSpec(Semantics{
      .role = SemanticRole::Image,
      .label = *config_->label,
      .value = FormatHex(config_->color),
      .selected = config_->selected ? std::optional<bool>{true} : std::nullopt,
      .descendants = SemanticDescendantPolicy::Exclude,
  }));
  return std::move(*this);
}

ColorSwatches::ColorSwatches(std::shared_ptr<detail::SwatchesConfig> config)
    : huxerui::detail::TypedView<ColorSwatches>(detail::BuildColorSwatches(config)), config_(std::move(config)) {}

ColorSwatches::ColorSwatches(std::vector<SwatchItem> items)
    : ColorSwatches(std::make_shared<detail::SwatchesConfig>(detail::SwatchesConfig{.items = std::move(items)})) {}

ColorSwatches::ColorSwatches(std::span<const Color> colors)
    : ColorSwatches([colors] {
        std::vector<SwatchItem> items;
        items.reserve(colors.size());
        for (const Color& c : colors) {
          items.push_back(SwatchItem{.color = ClampColor(c), .label = {}});
        }
        return std::make_shared<detail::SwatchesConfig>(detail::SwatchesConfig{.items = std::move(items)});
      }()) {}

ColorSwatches ColorSwatches::Selected(std::optional<Color> color) && {
  config_->selected = color ? std::optional<Color>{ClampColor(*color)} : std::nullopt;
  return std::move(*this);
}

ColorSwatches ColorSwatches::Columns(std::size_t count) && {
  config_->columns = count;
  return std::move(*this);
}

ColorSwatches ColorSwatches::SwatchSize(float size) && {
  if (!std::isfinite(size) || size <= 0.0F) {
    throw std::invalid_argument("ColorSwatches swatch size must be finite and strictly positive");
  }
  config_->swatch_size = size;
  return std::move(*this);
}

ColorSwatches ColorSwatches::Circle(bool circle) && {
  config_->circle = circle;
  return std::move(*this);
}

ColorSwatches ColorSwatches::Style(ColorPickerStyle style) && {
  config_->explicit_style = std::move(style);
  return std::move(*this);
}

ColorSwatches ColorSwatches::Label(StringVariant accessible_label) && {
  config_->label = std::move(accessible_label);
  return std::move(*this);
}

ColorInput::ColorInput(std::shared_ptr<detail::InputConfig> config)
    : huxerui::detail::TypedView<ColorInput>(detail::BuildColorInput(config)), config_(std::move(config)) {}

ColorInput::ColorInput(Color value)
    : ColorInput(std::make_shared<detail::InputConfig>(detail::InputConfig{.value = ClampColor(value)})) {}

ColorInput ColorInput::Format(ColorFormat format) && {
  config_->controlled_format = format;
  return std::move(*this);
}

ColorInput ColorInput::AvailableFormats(std::vector<ColorFormat> formats) && {
  if (formats.empty()) {
    throw std::invalid_argument("ColorInput available formats must not be empty");
  }
  config_->available_formats = std::move(formats);
  return std::move(*this);
}

ColorInput ColorInput::ShowAlpha(bool show) && {
  config_->show_alpha = show;
  return std::move(*this);
}

ColorInput ColorInput::Style(ColorPickerStyle style) && {
  config_->explicit_style = std::move(style);
  return std::move(*this);
}

ColorInput ColorInput::Label(StringVariant accessible_label) && {
  config_->label = std::move(accessible_label);
  return std::move(*this);
}

} // namespace huxerui::colorpicker
