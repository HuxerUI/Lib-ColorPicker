#include <huxerui/colorpicker/picker.h>

#include "internal_paint.h"

#include <huxerui/environment.h>
#include <huxerui/modifier.h>
#include <huxerui/semantics.h>
#include <huxerui/theme.h>

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace huxerui::colorpicker {
namespace detail {

struct PickerConfig {
  Color value;
  ColorSpaceModel color_space = ColorSpaceModel::Hsv;
  ColorPickerLayout layout = ColorPickerLayout::Standard;
  bool show_alpha = true;
  bool show_preview = true;
  std::optional<Color> reference_color{};
  bool show_inputs = true;
  std::optional<ColorFormat> controlled_format{};
  std::vector<ColorFormat> available_formats{
      ColorFormat::Hex,
      ColorFormat::Rgb,
      ColorFormat::Hsl,
      ColorFormat::Oklch,
  };
  std::vector<SwatchItem> swatches{};
  std::size_t swatch_columns = 0;
  bool show_eyedropper = false;
  std::optional<ColorPickerStyle> explicit_style{};
  StringVariant label{"Color picker"};
};

namespace {

struct PolarHueCache {
  float hue = 0.0F;
  Color last_color{};
  ColorSpaceModel last_model = ColorSpaceModel::Hsv;
  bool initialized = false;

  bool operator==(const PolarHueCache&) const = default;
};

float ExtractHueForModel(Color color, ColorSpaceModel model, float fallback) noexcept {
  switch (model) {
    case ColorSpaceModel::Hsv:
      return ToHsv(color, fallback).h;
    case ColorSpaceModel::Hsl:
      return ToHsl(color, fallback).h;
    case ColorSpaceModel::Oklch:
      return ToOklch(color, fallback).h;
  }
  return fallback;
}

Color ReplaceHueForModel(Color color, ColorSpaceModel model, float new_hue, float preserve_hue) noexcept {
  const float h = NormalizeHue(new_hue);
  switch (model) {
    case ColorSpaceModel::Hsv: {
      HsvColor hsv = ToHsv(color, preserve_hue);
      hsv.h = h;
      return FromHsv(hsv);
    }
    case ColorSpaceModel::Hsl: {
      HslColor hsl = ToHsl(color, preserve_hue);
      hsl.h = h;
      return FromHsl(hsl);
    }
    case ColorSpaceModel::Oklch: {
      OklchColor lch = ToOklch(color, preserve_hue);
      lch.h = h;
      return FromOklch(lch);
    }
  }
  return color;
}

[[huxerui::composable]] View BuildColorPicker(std::shared_ptr<PickerConfig> config) {
  const ThemeSpec& theme = UseTheme();
  ColorPickerStyle style = ResolveEffectiveStyle(theme, UseEnvironment<ColorPickerStyle>(), config->explicit_style);
  if (config->layout == ColorPickerLayout::Compact) {
    style.padding = EdgeInsets::All(8.0F);
    style.section_spacing = 8.0F;
    style.control_spacing = 6.0F;
    style.area_height = std::min(style.area_height, 132.0F);
    style.swatch_size = std::min(style.swatch_size, 20.0F);
  }

  const EventEmitter events = UseEvents();
  const Color controlled = ClampColor(config->value);
  const ColorSpaceModel model = config->color_space;
  const bool show_alpha = config->show_alpha;

  const auto polar_cache = UseState(PolarHueCache{});
  const PolarHueCache cached = polar_cache.Get();

  float active_hue = 0.0F;
  if (!cached.initialized || cached.last_model != model || !ColorsApproximatelyEqual(cached.last_color, controlled)) {
    active_hue = ExtractHueForModel(controlled, model, cached.initialized ? cached.hue : 0.0F);
  } else {
    active_hue = cached.hue;
  }

  const auto sanitize_output = [show_alpha](Color next) -> Color {
    Color clamped = ClampColor(next);
    if (!show_alpha) {
      clamped.alpha = 1.0F;
    }
    return clamped;
  };

  Views sections;

  sections.Add(
      ColorArea(controlled)
          .Model(model)
          .Hue(active_hue)
          .Style(style)
          .OnStarted([events](Color start) { events.Emit<ColorPickerEvents::Started>(start); })
          .OnChanged([polar_cache, active_hue, model, sanitize_output, events](Color next) {
            const Color clamped = sanitize_output(next);
            polar_cache = PolarHueCache{
                .hue = active_hue,
                .last_color = clamped,
                .last_model = model,
                .initialized = true,
            };
            events.Emit<ColorPickerEvents::Changed>(clamped);
          })
          .OnCommitted([polar_cache, active_hue, model, sanitize_output, events](Color final_color) {
            const Color clamped = sanitize_output(final_color);
            polar_cache = PolarHueCache{
                .hue = active_hue,
                .last_color = clamped,
                .last_model = model,
                .initialized = true,
            };
            events.Emit<ColorPickerEvents::Committed>(clamped);
          })
          .OnCanceled([events]() { events.Emit<ColorPickerEvents::Canceled>(); }));

  Views slider_stack;
  slider_stack.Add(
      HueSlider(active_hue)
          .Spectrum(model)
          .Style(style)
          .OnStarted([controlled, events](float) { events.Emit<ColorPickerEvents::Started>(controlled); })
          .OnChanged([polar_cache, controlled, model, active_hue, sanitize_output, events](float next_hue) {
            const Color next = sanitize_output(ReplaceHueForModel(controlled, model, next_hue, active_hue));
            polar_cache = PolarHueCache{
                .hue = NormalizeHue(next_hue),
                .last_color = next,
                .last_model = model,
                .initialized = true,
            };
            events.Emit<ColorPickerEvents::Changed>(next);
          })
          .OnCommitted([polar_cache, controlled, model, active_hue, sanitize_output, events](float final_hue) {
            const Color next = sanitize_output(ReplaceHueForModel(controlled, model, final_hue, active_hue));
            polar_cache = PolarHueCache{
                .hue = NormalizeHue(final_hue),
                .last_color = next,
                .last_model = model,
                .initialized = true,
            };
            events.Emit<ColorPickerEvents::Committed>(next);
          })
          .OnCanceled([events]() { events.Emit<ColorPickerEvents::Canceled>(); }));

  if (show_alpha) {
    slider_stack.Add(
        AlphaSlider(controlled)
            .Style(style)
            .OnStarted([events](Color start) { events.Emit<ColorPickerEvents::Started>(start); })
            .OnChanged([polar_cache, active_hue, model, events](Color next) {
              const Color clamped = ClampColor(next);
              polar_cache = PolarHueCache{
                  .hue = active_hue,
                  .last_color = clamped,
                  .last_model = model,
                  .initialized = true,
              };
              events.Emit<ColorPickerEvents::Changed>(clamped);
            })
            .OnCommitted([polar_cache, active_hue, model, events](Color final_color) {
              const Color clamped = ClampColor(final_color);
              polar_cache = PolarHueCache{
                  .hue = active_hue,
                  .last_color = clamped,
                  .last_model = model,
                  .initialized = true,
              };
              events.Emit<ColorPickerEvents::Committed>(clamped);
            })
            .OnCanceled([events]() { events.Emit<ColorPickerEvents::Canceled>(); }));
  }

  Views controls_row;
  if (config->show_preview) {
    const float preview_size = show_alpha ? 44.0F : 28.0F;
    ColorSwatch preview = ColorSwatch(controlled)
                              .ReferenceColor(config->reference_color)
                              .Size(preview_size)
                              .Style(style)
                              .Label(config->reference_color.has_value() ? "Reset to reference color" : "Selected color");
    if (config->reference_color.has_value()) {
      const Color ref_color = sanitize_output(*config->reference_color);
      controls_row.Add(std::move(preview)
                           .OnClick([polar_cache, ref_color, model, active_hue, events]() {
                             polar_cache = PolarHueCache{
                                 .hue = ExtractHueForModel(ref_color, model, active_hue),
                                 .last_color = ref_color,
                                 .last_model = model,
                                 .initialized = true,
                             };
                             events.Emit<ColorPickerEvents::Changed>(ref_color);
                             events.Emit<ColorPickerEvents::Committed>(ref_color);
                           })
                           .With(PointerCursor(PointerCursorKind::Hand)));
    } else {
      controls_row.Add(std::move(preview));
    }
  }

  if (config->show_eyedropper) {
    controls_row.Add(
        IconButton(MakeEyedropperIconAsset(), "Pick color from screen")
            .OnClick([events]() { events.Emit<ColorPickerEvents::EyedropperRequested>(); }));
  }

  controls_row.Add(
      Column{std::move(slider_stack)}
          .With(Spacing(style.control_spacing), CrossAlign(CrossAxisAlignment::Stretch), Grow()));

  sections.Add(
      Row{std::move(controls_row)}
          .With(Spacing(style.control_spacing), CrossAlign(CrossAxisAlignment::Center)));

  if (config->show_inputs) {
    ColorInput input = ColorInput(controlled)
                           .AvailableFormats(config->available_formats)
                           .ShowAlpha(show_alpha)
                           .Style(style);
    if (config->controlled_format.has_value()) {
      input = std::move(input).Format(*config->controlled_format);
    }
    sections.Add(
        std::move(input)
            .OnChanged([polar_cache, model, active_hue, sanitize_output, events](Color next) {
              const Color clamped = sanitize_output(next);
              polar_cache = PolarHueCache{
                  .hue = ExtractHueForModel(clamped, model, active_hue),
                  .last_color = clamped,
                  .last_model = model,
                  .initialized = true,
              };
              events.Emit<ColorPickerEvents::Changed>(clamped);
            })
            .OnCommitted([polar_cache, model, active_hue, sanitize_output, events](Color final_color) {
              const Color clamped = sanitize_output(final_color);
              polar_cache = PolarHueCache{
                  .hue = ExtractHueForModel(clamped, model, active_hue),
                  .last_color = clamped,
                  .last_model = model,
                  .initialized = true,
              };
              events.Emit<ColorPickerEvents::Committed>(clamped);
            })
            .OnCanceled([events]() { events.Emit<ColorPickerEvents::Canceled>(); })
            .OnFormatChanged([events](ColorFormat fmt) { events.Emit<ColorPickerEvents::FormatChanged>(fmt); }));
  }

  if (!config->swatches.empty()) {
    sections.Add(
        ColorSwatches(config->swatches)
            .Selected(controlled)
            .Columns(config->swatch_columns)
            .Style(style)
            .OnChanged([polar_cache, model, active_hue, sanitize_output, events](Color next) {
              const Color clamped = sanitize_output(next);
              polar_cache = PolarHueCache{
                  .hue = ExtractHueForModel(clamped, model, active_hue),
                  .last_color = clamped,
                  .last_model = model,
                  .initialized = true,
              };
              events.Emit<ColorPickerEvents::Changed>(clamped);
            })
            .OnCommitted([polar_cache, model, active_hue, sanitize_output, events](Color final_color) {
              const Color clamped = sanitize_output(final_color);
              polar_cache = PolarHueCache{
                  .hue = ExtractHueForModel(clamped, model, active_hue),
                  .last_color = clamped,
                  .last_model = model,
                  .initialized = true,
              };
              events.Emit<ColorPickerEvents::Committed>(clamped);
            }));
  }

  View panel = Column{std::move(sections)}
                   .With(Spacing(style.section_spacing),
                         CrossAlign(CrossAxisAlignment::Stretch),
                         Padding(style.padding),
                         Background(style.background),
                         CornerRadius(style.corner_radii),
                         Semantics{.role = SemanticRole::Generic, .label = config->label});
  if (style.border.has_value()) {
    panel = std::move(panel).With(*style.border);
  }
  return panel;
}

} // namespace
} // namespace detail

ColorPicker::ColorPicker(std::shared_ptr<detail::PickerConfig> config)
    : huxerui::detail::TypedView<ColorPicker>(detail::BuildColorPicker(config)), config_(std::move(config)) {}

ColorPicker::ColorPicker(Color value)
    : ColorPicker(std::make_shared<detail::PickerConfig>(detail::PickerConfig{.value = ClampColor(value)})) {}

void ColorPicker::EnableEyedropperButton() {
  config_->show_eyedropper = true;
}

ColorPicker ColorPicker::ColorSpace(ColorSpaceModel model) && {
  config_->color_space = model;
  return std::move(*this);
}

ColorPicker ColorPicker::Layout(ColorPickerLayout layout) && {
  config_->layout = layout;
  return std::move(*this);
}

ColorPicker ColorPicker::ShowAlpha(bool show) && {
  config_->show_alpha = show;
  return std::move(*this);
}

ColorPicker ColorPicker::ShowPreview(bool show) && {
  config_->show_preview = show;
  return std::move(*this);
}

ColorPicker ColorPicker::ReferenceColor(std::optional<Color> previous) && {
  config_->reference_color = previous ? std::optional<Color>{ClampColor(*previous)} : std::nullopt;
  return std::move(*this);
}

ColorPicker ColorPicker::ShowInputs(bool show) && {
  config_->show_inputs = show;
  return std::move(*this);
}

ColorPicker ColorPicker::Format(ColorFormat format) && {
  config_->controlled_format = format;
  return std::move(*this);
}

ColorPicker ColorPicker::AvailableFormats(std::vector<ColorFormat> formats) && {
  if (formats.empty()) {
    throw std::invalid_argument("ColorPicker available formats must not be empty");
  }
  config_->available_formats = std::move(formats);
  return std::move(*this);
}

ColorPicker ColorPicker::Swatches(std::vector<SwatchItem> items) && {
  config_->swatches = std::move(items);
  return std::move(*this);
}

ColorPicker ColorPicker::Swatches(std::span<const Color> colors) && {
  config_->swatches.clear();
  config_->swatches.reserve(colors.size());
  for (const Color& c : colors) {
    config_->swatches.push_back(SwatchItem{.color = ClampColor(c), .label = {}});
  }
  return std::move(*this);
}

ColorPicker ColorPicker::SwatchColumns(std::size_t columns) && {
  config_->swatch_columns = columns;
  return std::move(*this);
}

ColorPicker ColorPicker::ShowEyedropper(bool show) && {
  config_->show_eyedropper = show;
  return std::move(*this);
}

ColorPicker ColorPicker::Style(ColorPickerStyle style) && {
  config_->explicit_style = std::move(style);
  return std::move(*this);
}

ColorPicker ColorPicker::Label(StringVariant accessible_label) && {
  config_->label = std::move(accessible_label);
  return std::move(*this);
}

} // namespace huxerui::colorpicker
