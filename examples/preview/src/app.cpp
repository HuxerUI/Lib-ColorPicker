#include <huxerui/colorpicker.h>
#include <huxerui/huxerui.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace huxerui;
namespace cp = huxerui::colorpicker;

namespace {

std::string FormatDecimal(float value, int decimals) {
  char buf[32];
  std::snprintf(buf, sizeof(buf), "%.*f", decimals, static_cast<double>(value));
  return std::string(buf);
}

std::string FormatContrastRatio(float ratio) {
  return FormatDecimal(ratio, 2) + ":1";
}

std::string ContrastBadgeLabel(float ratio) {
  if (ratio >= 7.0F) {
    return "AAA";
  }
  if (ratio >= 4.5F) {
    return "AA";
  }
  if (ratio >= 3.0F) {
    return "AA Large";
  }
  return "Fail";
}

Color WithAlpha(Color c, float alpha) {
  return Color{c.red, c.green, c.blue, std::clamp(alpha, 0.0F, 1.0F)};
}

View StudioCard(const ThemeSpec& theme, View content, EdgeInsets padding = EdgeInsets::All(16.0F)) {
  const bool dark = theme.brightness == ThemeBrightness::Dark;
  const Color border_color = WithAlpha(theme.colors.outline, dark ? 0.30F : 0.18F);
  return Stack{std::move(content)}
      .With(Padding(padding),
            Background(theme.colors.surface_container),
            CornerRadius(12.0F),
            Border{border_color, 1.0F},
            Shadow{Color::Rgb(0, 0, 0, dark ? 0.24F : 0.06F), Point{0.0F, 3.0F}, 12.0F, 0.0F});
}

View SectionCaption(const ThemeSpec& theme, const std::string& title, const std::string& subtitle = {}) {
  const TextStyle title_style{
      Font::System(14.0F).WithFamily(theme.typography.family).WithWeight(FontWeight::SemiBold),
      theme.colors.on_surface,
  };
  const TextStyle sub_style{
      Font::System(12.0F).WithFamily(theme.typography.family),
      theme.colors.on_surface_variant,
  };
  if (subtitle.empty()) {
    return Text(title).Style(title_style);
  }
  return Row{
      Text(title).Style(title_style),
      Spacer(),
      Text(subtitle).Style(sub_style),
  }.With(CrossAlign(CrossAxisAlignment::Center));
}

View ContrastPill(const std::string& target, float ratio, Color surface_bg) {
  const bool pass = ratio >= 4.5F;
  const Color bg = pass ? Color::Rgb(22, 163, 74, 0.22F) : Color::Rgb(220, 38, 38, 0.22F);
  const Color fg = cp::PickContrastingColor(surface_bg);
  return Row{
      Text(target + " " + FormatContrastRatio(ratio))
          .Style(TextStyle{Font::System(11.5F).WithWeight(FontWeight::Medium), fg}),
      Text(ContrastBadgeLabel(ratio))
          .Style(TextStyle{Font::System(10.5F).WithWeight(FontWeight::Bold), fg})
          .With(Padding(EdgeInsets::Symmetric(6.0F, 2.0F)), Background(bg), CornerRadius(999.0F)),
  }.With(Spacing(6.0F),
         CrossAlign(CrossAxisAlignment::Center),
         Padding(EdgeInsets::Symmetric(10.0F, 5.0F)),
         Background(WithAlpha(fg, 0.14F)),
         CornerRadius(999.0F));
}

struct CheckerColorFill {
  class Extension;

  Color color;
  Color checker_light;
  Color checker_dark;
  float corner_radius = 10.0F;
};

class CheckerColorFill::Extension final : public NodeExtension {
public:
  Extension(ViewNode& node, const CheckerColorFill& spec) {
    Update(node, spec);
  }

  void Update(ViewNode&, const CheckerColorFill& spec) {
    spec_ = spec;
    InvalidatePaint(PaintInvalidation::Content);
  }

  void PaintBehindContent(const ViewNode& node, PaintContext& paint) const override {
    const Rect bounds{0.0F, 0.0F, node.Bounds().width, node.Bounds().height};
    if (bounds.width <= 0.0F || bounds.height <= 0.0F) {
      return;
    }
    paint.PushClip(bounds, CornerRadii{spec_.corner_radius});
    paint.DrawRect(bounds, spec_.checker_light);
    constexpr float step = 8.0F;
    const int cols = static_cast<int>(std::ceil(bounds.width / step));
    const int rows = static_cast<int>(std::ceil(bounds.height / step));
    for (int r = 0; r < rows; ++r) {
      for (int c = (r & 1); c < cols; c += 2) {
        paint.DrawRect(Rect{static_cast<float>(c) * step, static_cast<float>(r) * step, step, step},
                       spec_.checker_dark);
      }
    }
    paint.DrawRect(bounds, spec_.color);
    paint.PopClip();
    paint.DrawBorder(bounds, Color::Rgb(0, 0, 0, 0.12F), StrokeStyle{.width = 1.0F},
                     CornerRadii{spec_.corner_radius});
  }

private:
  CheckerColorFill spec_{};
};

View HeroBanner(const ThemeSpec& theme, Color active, Color reference, const cp::FormatOptions& fmt_opts) {
  const bool dark = theme.brightness == ThemeBrightness::Dark;
  const Color checker_light = dark ? Color::Rgb(62, 68, 76) : Color::Rgb(255, 255, 255);
  const Color checker_dark = dark ? Color::Rgb(42, 46, 52) : Color::Rgb(224, 228, 234);

  const Color blended{
      active.red * active.alpha + checker_light.red * (1.0F - active.alpha),
      active.green * active.alpha + checker_light.green * (1.0F - active.alpha),
      active.blue * active.alpha + checker_light.blue * (1.0F - active.alpha),
      1.0F,
  };
  const Color fg = cp::PickContrastingColor(blended);
  const Color fg_muted = WithAlpha(fg, 0.80F);

  const float vs_white = cp::ContrastRatio(active, Color::White());
  const float vs_black = cp::ContrastRatio(active, Color::Black());

  View hero_surface =
      Column{
          Row{
              Text(cp::FormatHex(active, fmt_opts))
                  .Style(TextStyle{Font::System(26.0F).WithWeight(FontWeight::Bold), fg}),
              Spacer(),
              Row{
                  ContrastPill("White", vs_white, blended),
                  ContrastPill("Black", vs_black, blended),
              }.With(Spacing(6.0F)),
          }.With(CrossAlign(CrossAxisAlignment::Center)),
          Spacer(),
          Flow{
              Text(cp::FormatRgb(active, fmt_opts)).Style(TextStyle{Font::System(12.0F), fg_muted}),
              Text(cp::FormatHsl(active, fmt_opts)).Style(TextStyle{Font::System(12.0F), fg_muted}),
              Text(cp::FormatOklch(active, fmt_opts)).Style(TextStyle{Font::System(12.0F), fg_muted}),
          }.With(Spacing(12.0F)),
      }.With(Padding(16.0F),
             CrossAlign(CrossAxisAlignment::Stretch),
             Frame{.min_height = 112.0F},
             CheckerColorFill{
                 .color = active,
                 .checker_light = checker_light,
                 .checker_dark = checker_dark,
                 .corner_radius = 10.0F,
             });

  const Color btn_fg = cp::PickContrastingColor(blended);
  ButtonStyle accent_btn = ButtonStyle::Default();
  accent_btn.background = active;
  accent_btn.label_style = TextStyle{Font::System(13.0F).WithWeight(FontWeight::SemiBold), btn_fg};
  accent_btn.padding = EdgeInsets::Symmetric(16.0F, 8.0F);
  accent_btn.corner_radii = CornerRadii{8.0F};

  const cp::OklchColor lch = cp::ToOklch(active);
  const Color soft_surface = cp::FromOklch(cp::OklchColor{
      .l = dark ? 0.28F : 0.93F,
      .c = std::min(lch.c, 0.07F),
      .h = lch.h,
      .alpha = 1.0F,
  });
  const Color soft_fg = cp::FromOklch(cp::OklchColor{
      .l = dark ? 0.86F : 0.36F,
      .c = std::min(lch.c, 0.16F),
      .h = lch.h,
      .alpha = 1.0F,
  });

  View ui_preview_strip = Row{
      ProvideEnvironment(accent_btn, Button("Primary Action").OnClick([]() {})),
      Row{
          Canvas([active](PaintContext& paint, Size size) {
            paint.DrawCircle(Point{size.width * 0.5F, size.height * 0.5F}, 4.0F, active);
          }).With(Frame{.width = 10.0F, .height = 10.0F}),
          Text("Tonal Badge").Style(TextStyle{Font::System(12.5F).WithWeight(FontWeight::Medium), soft_fg}),
      }.With(Spacing(6.0F),
             CrossAlign(CrossAxisAlignment::Center),
             Padding(EdgeInsets::Symmetric(12.0F, 7.0F)),
             Background(soft_surface),
             CornerRadius(999.0F)),
      Spacer(),
      Row{
          Text("Ref").Style(TextStyle{Font::System(11.5F), theme.colors.on_surface_variant}),
          cp::ColorSwatch(active).ReferenceColor(reference).Size(28.0F),
          Text("Now").Style(TextStyle{Font::System(11.5F), theme.colors.on_surface_variant}),
      }.With(Spacing(6.0F), CrossAlign(CrossAxisAlignment::Center)),
  }.With(Spacing(10.0F), CrossAlign(CrossAxisAlignment::Center));

  return StudioCard(
      theme,
      Column{
          std::move(hero_surface),
          std::move(ui_preview_strip),
      }.With(Spacing(14.0F), CrossAlign(CrossAxisAlignment::Stretch)));
}

View ChannelSliderRow(const ThemeSpec& theme,
                      const std::string& label,
                      const std::string& readout,
                      Color active,
                      cp::ColorChannel channel,
                      float preserve_hue,
                      const State<Color>& active_color) {
  return Row{
      Text(label)
          .Style(TextStyle{Font::System(12.5F).WithWeight(FontWeight::Medium), theme.colors.on_surface_variant})
          .With(Frame{.width = 68.0F}),
      cp::ColorChannelSlider(active, channel)
          .PreserveHue(preserve_hue)
          .OnChanged([active_color](Color next) { active_color = next; })
          .With(Grow()),
      Text(readout)
          .Style(TextStyle{Font::System(12.5F), theme.colors.on_surface})
          .Align(TextAlign::Trailing)
          .With(Frame{.width = 56.0F}),
  }.With(Spacing(10.0F), CrossAlign(CrossAxisAlignment::Center));
}

[[huxerui::composable]] View StudioWorkspace() {
  const ThemeSpec& theme = UseTheme();
  const auto clipboard = UseApplication().Clipboard();

  const auto active_color = UseState(Color::Rgb(31, 111, 235));
  const auto reference_color = UseState(Color::Rgb(31, 111, 235));
  const auto space_index = UseState(std::size_t{2});
  const auto palette_index = UseState(std::size_t{0});
  const auto channel_group = UseState(std::size_t{1});
  const auto show_alpha = UseState(true);
  const auto compact_layout = UseState(false);
  const auto random_seed = UseState(std::uint32_t{42});
  const auto status_message = UseState(std::string("Drag the color plane or pick a harmony swatch"));

  const Color current = active_color.Get();
  const cp::ColorSpaceModel model = space_index.Get() == 0
                                        ? cp::ColorSpaceModel::Hsv
                                        : (space_index.Get() == 1 ? cp::ColorSpaceModel::Hsl : cp::ColorSpaceModel::Oklch);

  const cp::FormatOptions fmt_opts{
      .alpha = show_alpha.Get() ? cp::AlphaDisplayMode::Auto : cp::AlphaDisplayMode::Never,
  };

  std::vector<cp::SwatchItem> active_palette;
  switch (palette_index.Get()) {
    case 1:
      active_palette = cp::PresetPalettes::Material();
      break;
    case 2:
      active_palette = cp::PresetPalettes::Pastel();
      break;
    case 3:
      active_palette = cp::PresetPalettes::Grayscale();
      break;
    default:
      active_palette = cp::PresetPalettes::Basic();
      break;
  }

  ButtonStyle secondary_btn = ButtonStyle::Default();
  secondary_btn.background = theme.colors.surface_container_highest;
  secondary_btn.label_style = TextStyle{Font::System(12.5F).WithWeight(FontWeight::Medium), theme.colors.on_surface};
  secondary_btn.padding = EdgeInsets::Symmetric(12.0F, 7.0F);
  secondary_btn.corner_radii = CornerRadii{8.0F};

  View left_column = Column{
      StudioCard(
          theme,
          Column{
              SectionCaption(theme, "Color Picker", space_index.Get() == 2 ? "Perceptual OKLCH" : "sRGB Plane"),
              SegmentedButton(
                  {
                      SegmentedButtonItem("HSV"),
                      SegmentedButtonItem("HSL"),
                      SegmentedButtonItem("OKLCH"),
                  },
                  space_index)
                  .OnChanged([space_index](std::size_t idx) { space_index = idx; }),
              Row{
                  Chip("Alpha", show_alpha.Get()).OnChanged([show_alpha](bool v) { show_alpha = v; }),
                  Chip("Compact", compact_layout.Get()).OnChanged([compact_layout](bool v) { compact_layout = v; }),
              }.With(Spacing(8.0F)),
              cp::ColorPicker(active_color)
                  .ColorSpace(model)
                  .Layout(compact_layout.Get() ? cp::ColorPickerLayout::Compact : cp::ColorPickerLayout::Standard)
                  .ShowAlpha(show_alpha.Get())
                  .ReferenceColor(reference_color.Get())
                  .Swatches(active_palette)
                  .SwatchColumns(8)
                  .OnChanged([active_color](Color next) { active_color = next; })
                  .OnCommitted([active_color, status_message](Color final_color) {
                    active_color = final_color;
                    status_message = "Committed " + cp::FormatHex(final_color);
                  })
                  .OnEyedropperRequested([active_color, status_message]() {
                    const Color sampled = Color::Rgb(16, 185, 129);
                    active_color = sampled;
                    status_message = "Eyedropper hook sampled " + cp::FormatHex(sampled);
                  }),
              Flow{
                  Chip("Basic", palette_index.Get() == 0).OnChanged([palette_index](bool) { palette_index = 0; }),
                  Chip("Material", palette_index.Get() == 1).OnChanged([palette_index](bool) { palette_index = 1; }),
                  Chip("Pastel", palette_index.Get() == 2).OnChanged([palette_index](bool) { palette_index = 2; }),
                  Chip("Gray", palette_index.Get() == 3).OnChanged([palette_index](bool) { palette_index = 3; }),
              }.With(Spacing(6.0F)),
              Divider(),
              ProvideEnvironment(
                  secondary_btn,
                  Row{
                      Button("Copy HEX")
                          .OnClick([clipboard, current, fmt_opts, status_message]() {
                            const std::string hex = cp::FormatHex(current, fmt_opts);
                            clipboard->WriteText(hex);
                            status_message = "Copied " + hex + " to clipboard";
                          })
                          .With(Grow()),
                      Button("Pin Ref")
                          .OnClick([reference_color, current, status_message]() {
                            reference_color = current;
                            status_message = "Pinned reference " + cp::FormatHex(current);
                          })
                          .With(Grow()),
                      Button("Random")
                          .OnClick([active_color, random_seed, status_message]() {
                            const std::uint32_t next_seed = random_seed.Get() * 1664525U + 1013904223U;
                            random_seed = next_seed;
                            const float h = static_cast<float>(next_seed % 360U);
                            const float l = 0.52F + static_cast<float>((next_seed >> 9U) % 24U) * 0.01F;
                            const float c = 0.14F + static_cast<float>((next_seed >> 16U) % 10U) * 0.01F;
                            const Color generated = cp::FromOklch(cp::OklchColor{.l = l, .c = c, .h = h, .alpha = 1.0F});
                            active_color = generated;
                            status_message = "Generated OKLCH accent " + cp::FormatHex(generated);
                          })
                          .With(Grow()),
                  }.With(Spacing(8.0F))),
          }.With(Spacing(12.0F), CrossAlign(CrossAxisAlignment::Stretch))),
  }.With(Frame{.width = 368.0F}, CrossAlign(CrossAxisAlignment::Stretch));

  const cp::OklchColor base_lch = cp::ToOklch(current);
  const std::array<float, 9> ramp_steps{0.94F, 0.86F, 0.77F, 0.67F, 0.57F, 0.47F, 0.37F, 0.27F, 0.18F};
  std::vector<cp::SwatchItem> tonal_ramp;
  tonal_ramp.reserve(ramp_steps.size());
  for (std::size_t i = 0; i < ramp_steps.size(); ++i) {
    const float l = ramp_steps[i];
    const float c = std::min(base_lch.c, cp::MaxSrgbChroma(l, base_lch.h));
    tonal_ramp.push_back(cp::SwatchItem{
        .color = cp::FromOklch(cp::OklchColor{.l = l, .c = c, .h = base_lch.h, .alpha = 1.0F}),
        .label = "Tone " + std::to_string((i + 1) * 100),
    });
  }

  const auto harmony_color = [&](float offset_deg) -> Color {
    return cp::FromOklch(cp::OklchColor{
        .l = std::clamp(base_lch.l, 0.25F, 0.82F),
        .c = std::max(base_lch.c, 0.10F),
        .h = cp::NormalizeHue(base_lch.h + offset_deg),
        .alpha = current.alpha,
    });
  };
  const std::vector<cp::SwatchItem> harmonies{
      {harmony_color(0.0F), "Base"},
      {harmony_color(30.0F), "Analogous +30"},
      {harmony_color(-30.0F), "Analogous -30"},
      {harmony_color(120.0F), "Triadic +120"},
      {harmony_color(240.0F), "Triadic +240"},
      {harmony_color(150.0F), "Split Comp A"},
      {harmony_color(210.0F), "Split Comp B"},
      {harmony_color(180.0F), "Complementary"},
  };

  View palette_studio_card = StudioCard(
      theme,
      Column{
          SectionCaption(theme, "OKLCH Tonal Ramp", "Perceptually uniform 100 - 900"),
          cp::ColorSwatches(tonal_ramp)
              .Selected(current)
              .Columns(9)
              .SwatchSize(32.0F)
              .Label("OKLCH tonal ramp")
              .OnCommitted([active_color, status_message](Color chosen) {
                active_color = chosen;
                status_message = "Picked tonal shade " + cp::FormatHex(chosen);
              }),
          Divider(),
          SectionCaption(theme, "Harmonies", "Analogous • Triadic • Complementary"),
          cp::ColorSwatches(harmonies)
              .Selected(current)
              .Columns(8)
              .SwatchSize(32.0F)
              .Circle(true)
              .Label("Color harmonies")
              .OnCommitted([active_color, status_message](Color chosen) {
                active_color = chosen;
                status_message = "Picked harmony " + cp::FormatHex(chosen);
              }),
      }.With(Spacing(12.0F), CrossAlign(CrossAxisAlignment::Stretch)));

  const cp::HslColor cur_hsl = cp::ToHsl(current);
  Views channel_rows;
  if (channel_group.Get() == 0) {
    channel_rows.Add(ChannelSliderRow(theme, "Red", std::to_string(static_cast<int>(std::lround(current.red * 255.0F))),
                                      current, cp::ColorChannel::Red, base_lch.h, active_color));
    channel_rows.Add(ChannelSliderRow(theme, "Green",
                                      std::to_string(static_cast<int>(std::lround(current.green * 255.0F))), current,
                                      cp::ColorChannel::Green, base_lch.h, active_color));
    channel_rows.Add(ChannelSliderRow(theme, "Blue", std::to_string(static_cast<int>(std::lround(current.blue * 255.0F))),
                                      current, cp::ColorChannel::Blue, base_lch.h, active_color));
  } else if (channel_group.Get() == 1) {
    channel_rows.Add(ChannelSliderRow(theme, "Lightness", FormatDecimal(base_lch.l * 100.0F, 1) + "%", current,
                                      cp::ColorChannel::OklchLightness, base_lch.h, active_color));
    channel_rows.Add(ChannelSliderRow(theme, "Chroma", FormatDecimal(base_lch.c, 3), current,
                                      cp::ColorChannel::OklchChroma, base_lch.h, active_color));
    channel_rows.Add(ChannelSliderRow(theme, "Hue", FormatDecimal(base_lch.h, 1) + " deg", current,
                                      cp::ColorChannel::OklchHue, base_lch.h, active_color));
  } else {
    channel_rows.Add(ChannelSliderRow(theme, "Hue", std::to_string(static_cast<int>(std::lround(cur_hsl.h))) + " deg",
                                      current, cp::ColorChannel::Hue, cur_hsl.h, active_color));
    channel_rows.Add(ChannelSliderRow(theme, "Saturation",
                                      std::to_string(static_cast<int>(std::lround(cur_hsl.s * 100.0F))) + "%", current,
                                      cp::ColorChannel::HslSaturation, cur_hsl.h, active_color));
    channel_rows.Add(ChannelSliderRow(theme, "Lightness",
                                      std::to_string(static_cast<int>(std::lround(cur_hsl.l * 100.0F))) + "%", current,
                                      cp::ColorChannel::HslLightness, cur_hsl.h, active_color));
  }
  channel_rows.Add(ChannelSliderRow(theme, "Opacity",
                                    std::to_string(static_cast<int>(std::lround(current.alpha * 100.0F))) + "%", current,
                                    cp::ColorChannel::Alpha, base_lch.h, active_color));

  View channel_lab_card = StudioCard(
      theme,
      Column{
          Row{
              SectionCaption(theme, "Channel Inspector"),
              Spacer(),
              SegmentedButton(
                  {
                      SegmentedButtonItem("RGB"),
                      SegmentedButtonItem("OKLCH"),
                      SegmentedButtonItem("HSL"),
                  },
                  channel_group)
                  .OnChanged([channel_group](std::size_t idx) { channel_group = idx; }),
          }.With(CrossAlign(CrossAxisAlignment::Center)),
          Column{std::move(channel_rows)}.With(Spacing(8.0F), CrossAlign(CrossAxisAlignment::Stretch)),
      }.With(Spacing(12.0F), CrossAlign(CrossAxisAlignment::Stretch)));

  View right_column = Column{
      HeroBanner(theme, current, reference_color.Get(), fmt_opts),
      std::move(palette_studio_card),
      std::move(channel_lab_card),
      Text(status_message.Get()).Style(TextStyle{Font::System(12.0F), theme.colors.on_surface_variant}),
  }.With(Spacing(16.0F), CrossAlign(CrossAxisAlignment::Stretch), Grow());

  return ScrollView(
      Row{
          std::move(left_column),
          std::move(right_column),
      }.With(Spacing(20.0F),
             Padding(EdgeInsets::Symmetric(24.0F, 20.0F)),
             CrossAlign(CrossAxisAlignment::Start)));
}

[[huxerui::composable]] View StudioShell(const State<std::size_t>& theme_index) {
  const ThemeSpec& theme = UseTheme();
  const bool dark = theme.brightness == ThemeBrightness::Dark;

  View header = Row{
      Row{
          Canvas([primary = theme.colors.primary](PaintContext& paint, Size size) {
            paint.DrawRect(Rect{0.0F, 0.0F, size.width, size.height},
                           LinearGradient{
                               .start = {0.0F, 0.0F},
                               .end = {1.0F, 1.0F},
                               .stops =
                                   {
                                       {0.0F, Color::Rgb(244, 63, 94)},
                                       {0.5F, primary},
                                       {1.0F, Color::Rgb(16, 185, 129)},
                                   },
                           },
                           CornerRadii{8.0F});
          }).With(Frame{.width = 28.0F, .height = 28.0F}),
          Column{
              Text("Chroma Studio")
                  .Style(TextStyle{Font::System(16.0F).WithWeight(FontWeight::Bold), theme.colors.on_surface}),
              Text("HuxerUI::ColorPicker Workbench")
                  .Style(TextStyle{Font::System(11.5F), theme.colors.on_surface_variant}),
          }.With(Spacing(1.0F)),
      }.With(Spacing(10.0F), CrossAlign(CrossAxisAlignment::Center)),
      Spacer(),
      SegmentedButton(
          {
              SegmentedButtonItem("Flat Light"),
              SegmentedButtonItem("Flat Dark"),
              SegmentedButtonItem("Material Light"),
              SegmentedButtonItem("Material Dark"),
          },
          theme_index)
          .OnChanged([theme_index](std::size_t idx) { theme_index = idx; }),
  }.With(Spacing(12.0F),
         Padding(EdgeInsets::Symmetric(24.0F, 12.0F)),
         Background(dark ? theme.colors.surface_container_low : theme.colors.surface),
         CrossAlign(CrossAxisAlignment::Center));

  return Column{
      std::move(header),
      Divider(),
      StudioWorkspace().With(Grow()),
  }.With(Background(theme.colors.background), CrossAlign(CrossAxisAlignment::Stretch), Grow());
}

View App() {
  const auto theme_index = UseState(std::size_t{0});

  switch (theme_index.Get()) {
    case 1:
      return FlatDarkTheme(StudioShell(theme_index));
    case 2:
      return MaterialTheme(StudioShell(theme_index));
    case 3:
      return MaterialDarkTheme(StudioShell(theme_index));
    default:
      return FlatTheme(StudioShell(theme_index));
  }
}

} // namespace

const Application application{
    App,
    {
        .window = {
            .title = "Chroma Studio — HuxerUI::ColorPicker",
            .initial_size = Size{1080.0F, 780.0F},
            .minimum_size = Size{820.0F, 600.0F},
        },
        .show_debug_overlay = false,
    },
};
