#include <huxerui/colorpicker.h>

#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

using namespace huxerui;
namespace cp = huxerui::colorpicker;

namespace {

void Check(bool condition, const char* message) {
  if (!condition) {
    throw std::runtime_error(message);
  }
}

bool Near(float a, float b, float eps = 1e-3F) {
  return std::fabs(a - b) <= eps;
}

bool ColorsNear(Color a, Color b, float eps = 2e-3F) {
  return Near(a.red, b.red, eps) && Near(a.green, b.green, eps) && Near(a.blue, b.blue, eps) &&
         Near(a.alpha, b.alpha, eps);
}

void TestHueAndClamp() {
  Check(Near(cp::NormalizeHue(0.0F), 0.0F), "NormalizeHue(0) failed");
  Check(Near(cp::NormalizeHue(360.0F), 0.0F), "NormalizeHue(360) failed");
  Check(Near(cp::NormalizeHue(-30.0F), 330.0F), "NormalizeHue(-30) failed");
  Check(Near(cp::NormalizeHue(750.0F), 30.0F), "NormalizeHue(750) failed");
  Check(Near(cp::NormalizeHue(std::numeric_limits<float>::quiet_NaN()), 0.0F), "NormalizeHue(NaN) failed");

  const Color dirty{-0.5F, 1.5F, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()};
  const Color clean = cp::ClampColor(dirty);
  Check(clean == Color{0.0F, 1.0F, 0.0F, 1.0F}, "ClampColor sanitization failed");
}

void TestLinearSrgbRoundTrip() {
  const std::vector<Color> samples{
      Color::Black(),
      Color::White(),
      Color::Rgb(31, 111, 235, 0.75F),
      Color::Rgb(12, 200, 90, 0.25F),
      Color::Rgb(245, 158, 11, 1.0F),
  };
  for (const Color& s : samples) {
    const cp::LinearSrgb lin = cp::ToLinearSrgb(s);
    const Color back = cp::FromLinearSrgb(lin);
    Check(ColorsNear(s, back, 1e-4F), "Linear sRGB round-trip drift");
  }
}

void TestHsvAndHslRoundTrips() {
  const std::vector<Color> samples{
      Color::Rgb(255, 0, 0),
      Color::Rgb(0, 255, 0),
      Color::Rgb(0, 0, 255),
      Color::Rgb(255, 255, 0),
      Color::Rgb(0, 255, 255),
      Color::Rgb(255, 0, 255),
      Color::Rgb(31, 111, 235, 0.6F),
      Color::Rgb(180, 72, 144, 0.85F),
      Color::Black(),
      Color::White(),
      Color::Rgb(128, 128, 128),
  };

  for (const Color& s : samples) {
    const cp::HsvColor hsv = cp::ToHsv(s, 215.0F);
    const Color from_hsv = cp::FromHsv(hsv);
    Check(ColorsNear(s, from_hsv, 1e-4F), "HSV round-trip mismatch");

    const cp::HslColor hsl = cp::ToHsl(s, 215.0F);
    const Color from_hsl = cp::FromHsl(hsl);
    Check(ColorsNear(s, from_hsl, 1e-4F), "HSL round-trip mismatch");
  }

  Check(Near(cp::ToHsv(Color::Black(), 142.0F).h, 142.0F), "ToHsv must preserve hue for black");
  Check(Near(cp::ToHsv(Color::White(), 277.0F).h, 277.0F), "ToHsv must preserve hue for white");
  Check(Near(cp::ToHsl(Color::Rgb(120, 120, 120), 63.0F).h, 63.0F), "ToHsl must preserve hue for gray");
}

void TestOklabOklchAndGamutMapping() {
  const std::vector<Color> samples{
      Color::Black(),
      Color::White(),
      Color::Rgb(31, 111, 235, 0.9F),
      Color::Rgb(239, 68, 68),
      Color::Rgb(34, 197, 94),
      Color::Rgb(168, 85, 247, 0.5F),
  };

  for (const Color& s : samples) {
    const cp::OklabColor lab = cp::ToOklab(s);
    Check(ColorsNear(s, cp::FromOklab(lab), 1e-3F), "Oklab round-trip mismatch");

    const cp::OklchColor lch = cp::ToOklch(s, 188.0F);
    Check(cp::IsInSrgbGamut(lch, 1e-3F), "Converted sRGB color should lie in sRGB gamut");
    Check(ColorsNear(s, cp::FromOklch(lch), 2e-3F), "OKLCH round-trip mismatch");
  }

  Check(Near(cp::ToOklch(Color::Black(), 210.0F).h, 210.0F), "ToOklch must preserve hue for black");
  Check(Near(cp::MaxSrgbChroma(0.0F, 120.0F), 0.0F), "MaxSrgbChroma at L=0 must be 0");
  Check(Near(cp::MaxSrgbChroma(1.0F, 120.0F), 0.0F), "MaxSrgbChroma at L=1 must be 0");

  const cp::OklchColor out_of_gamut{.l = 0.70F, .c = 0.40F, .h = 145.0F, .alpha = 0.8F};
  Check(!cp::IsInSrgbGamut(out_of_gamut), "High-chroma OKLCH should be out of sRGB gamut");
  const cp::OklchColor mapped = cp::ClampChromaToSrgb(out_of_gamut);
  Check(cp::IsInSrgbGamut(mapped, 1e-3F), "Clamped OKLCH must be inside sRGB gamut");
  Check(Near(mapped.l, out_of_gamut.l, 1e-4F), "Gamut mapping must preserve lightness");
  Check(Near(mapped.h, out_of_gamut.h, 1e-4F), "Gamut mapping must preserve hue");
  Check(Near(mapped.alpha, out_of_gamut.alpha, 1e-4F), "Gamut mapping must preserve alpha");
  Check(mapped.c <= cp::MaxSrgbChroma(out_of_gamut.l, out_of_gamut.h) + 1e-3F, "Mapped chroma exceeded MaxSrgbChroma");
}

void TestFormatAndParse() {
  const Color accent = Color::Rgb(31, 111, 235);
  Check(cp::FormatHex(accent) == "#1F6FEB", "FormatHex uppercase default failed");
  Check(cp::FormatHex(accent, {.uppercase_hex = false, .include_hash_prefix = false}) == "1f6feb",
        "FormatHex lowercase bare failed");
  Check(cp::FormatHex(Color::Rgb(31, 111, 235, 0.5F)) == "#1F6FEB80", "FormatHex auto alpha failed");
  Check(cp::FormatHex(Color::Rgb(31, 111, 235, 0.5F), {.alpha = cp::AlphaDisplayMode::Never}) == "#1F6FEB",
        "FormatHex suppress alpha failed");

  Check(cp::FormatRgb(accent) == "rgb(31, 111, 235)", "FormatRgb failed");
  Check(cp::FormatRgb(Color::Rgb(31, 111, 235, 0.5F)) == "rgba(31, 111, 235, 0.5)", "FormatRgb alpha failed");

  const auto hex3 = cp::ParseHex("#f80");
  Check(hex3.has_value() && ColorsNear(*hex3, Color::Rgb(255, 136, 0), 1e-3F), "ParseHex #RGB failed");

  const auto hex4 = cp::ParseHex("0f88");
  Check(hex4.has_value() && ColorsNear(*hex4, Color::Rgb(0, 255, 136, 136.0F / 255.0F), 1e-3F),
        "ParseHex bare RGBA failed");

  const auto hex8 = cp::ParseColor("  #1F6FEB80  ");
  Check(hex8.has_value() && hex8->detected_format == cp::ColorFormat::Hex && hex8->has_alpha &&
            ColorsNear(hex8->color, Color::Rgb(31, 111, 235, 128.0F / 255.0F), 2e-3F),
        "ParseColor #RRGGBBAA failed");

  const auto rgb_space = cp::ParseColor("rgb(31 111 235 / 50%)");
  Check(rgb_space.has_value() && rgb_space->detected_format == cp::ColorFormat::Rgb && rgb_space->has_alpha &&
            ColorsNear(rgb_space->color, Color::Rgb(31, 111, 235, 0.5F), 2e-3F),
        "ParseColor CSS4 rgb() failed");

  const auto hsl_parsed = cp::ParseColor("hsla(210deg, 100%, 50%, 0.75)");
  Check(hsl_parsed.has_value() && hsl_parsed->detected_format == cp::ColorFormat::Hsl && hsl_parsed->has_alpha &&
            ColorsNear(hsl_parsed->color, Color::Rgb(0, 128, 255, 0.75F), 5e-3F),
        "ParseColor hsla() failed");

  const std::string oklch_str = cp::FormatOklch(accent);
  const auto oklch_parsed = cp::ParseColor(oklch_str);
  Check(oklch_parsed.has_value() && oklch_parsed->detected_format == cp::ColorFormat::Oklch &&
            ColorsNear(oklch_parsed->color, accent, 8e-3F),
        "FormatOklch -> ParseColor round-trip failed");

  Check(!cp::ParseHex("#12345").has_value(), "Invalid 5-digit hex must fail");
  Check(!cp::ParseColor("rgb(10, 20)").has_value(), "Too few RGB channels must fail");
  Check(!cp::ParseColor("unknown(1, 2, 3)").has_value(), "Unknown color function must fail");
}

void TestContrastAndPresetsAndTheme() {
  Check(Near(cp::RelativeLuminance(Color::Black()), 0.0F, 1e-5F), "Black luminance must be 0");
  Check(Near(cp::RelativeLuminance(Color::White()), 1.0F, 1e-5F), "White luminance must be 1");
  Check(Near(cp::ContrastRatio(Color::Black(), Color::White()), 21.0F, 1e-2F), "Black/White contrast must be 21:1");
  Check(cp::PickContrastingColor(Color::Black()) == Color::White(), "PickContrastingColor on black must choose light");
  Check(cp::PickContrastingColor(Color::White()) != Color::White(), "PickContrastingColor on white must choose dark");

  Check(cp::PresetPalettes::Basic().size() == 16, "Basic preset size mismatch");
  Check(cp::PresetPalettes::Material().size() == 18, "Material preset size mismatch");
  Check(cp::PresetPalettes::Pastel().size() == 16, "Pastel preset size mismatch");
  Check(cp::PresetPalettes::Grayscale().size() == 10, "Grayscale preset size mismatch");

  const cp::ColorPickerStyle light_style = cp::ColorPickerStyle::FromTheme(HuxerLightThemeSpec());
  const cp::ColorPickerStyle dark_style = cp::ColorPickerStyle::FromTheme(HuxerDarkThemeSpec());
  Check(light_style != dark_style, "Light and dark derived ColorPickerStyle must differ");
  Check(cp::RelativeLuminance(light_style.checker_light) > cp::RelativeLuminance(dark_style.checker_light),
        "Dark theme checkerboard should be darker than light theme");

  bool threw = false;
  try {
    auto invalid = cp::ColorSwatch(Color::Black()).Size(0.0F);
    Check(!static_cast<bool>(invalid), "Should not reach after invalid ColorSwatch::Size");
  } catch (const std::invalid_argument&) {
    threw = true;
  }
  Check(threw, "ColorSwatch::Size(0) must throw std::invalid_argument");

  threw = false;
  try {
    auto invalid = cp::ColorInput(Color::Black()).AvailableFormats({});
    Check(!static_cast<bool>(invalid), "Should not reach after empty AvailableFormats");
  } catch (const std::invalid_argument&) {
    threw = true;
  }
  Check(threw, "ColorInput::AvailableFormats({}) must throw std::invalid_argument");
}

} // namespace

int main() {
  try {
    TestHueAndClamp();
    TestLinearSrgbRoundTrip();
    TestHsvAndHslRoundTrips();
    TestOklabOklchAndGamutMapping();
    TestFormatAndParse();
    TestContrastAndPresetsAndTheme();
    std::cout << "colorpicker_contract_tests: all passed\n";
    return 0;
  } catch (const std::exception& ex) {
    std::cerr << "colorpicker_contract_tests failed: " << ex.what() << '\n';
    return 1;
  }
}
