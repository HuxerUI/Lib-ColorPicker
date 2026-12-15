#include <huxerui/colorpicker/color_space.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <vector>

namespace huxerui::colorpicker {
namespace {

constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kDegToRad = kPi / 180.0F;
constexpr float kRadToDeg = 180.0F / kPi;
constexpr float kAchromaticEpsilon = 1e-6F;
constexpr float kOklchMaxSearchChroma = 0.45F;

float SanitizeUnit(float value, float fallback = 0.0F) noexcept {
  if (!std::isfinite(value)) {
    return fallback;
  }
  return std::clamp(value, 0.0F, 1.0F);
}

float SrgbChannelToLinear(float c) noexcept {
  const float clamped = SanitizeUnit(c);
  if (clamped <= 0.04045F) {
    return clamped / 12.92F;
  }
  return std::pow((clamped + 0.055F) / 1.055F, 2.4F);
}

float LinearChannelToSrgb(float c) noexcept {
  const float clamped = SanitizeUnit(c);
  if (clamped <= 0.0031308F) {
    return clamped * 12.92F;
  }
  return 1.055F * std::pow(clamped, 1.0F / 2.4F) - 0.055F;
}

LinearSrgb OklabToLinearSrgbRaw(OklabColor lab) noexcept {
  const float l_ = lab.l + 0.3963377774F * lab.a + 0.2158037573F * lab.b;
  const float m_ = lab.l - 0.1055613458F * lab.a - 0.0638541728F * lab.b;
  const float s_ = lab.l - 0.0894841775F * lab.a - 1.2914855480F * lab.b;

  const float l = l_ * l_ * l_;
  const float m = m_ * m_ * m_;
  const float s = s_ * s_ * s_;

  return LinearSrgb{
      .r = +4.0767416621F * l - 3.3077115913F * m + 0.2309699292F * s,
      .g = -1.2684380046F * l + 2.6097574011F * m - 0.3413193965F * s,
      .b = -0.0041960863F * l - 0.7034186147F * m + 1.7076147010F * s,
      .a = SanitizeUnit(lab.alpha, 1.0F),
  };
}

OklabColor OklchToOklab(OklchColor oklch) noexcept {
  const float l = SanitizeUnit(oklch.l);
  const float c = std::isfinite(oklch.c) ? std::max(0.0F, oklch.c) : 0.0F;
  const float rad = NormalizeHue(oklch.h) * kDegToRad;
  return OklabColor{
      .l = l,
      .a = c * std::cos(rad),
      .b = c * std::sin(rad),
      .alpha = SanitizeUnit(oklch.alpha, 1.0F),
  };
}

bool ShouldEmitAlpha(Color color, AlphaDisplayMode mode) noexcept {
  switch (mode) {
    case AlphaDisplayMode::Always:
      return true;
    case AlphaDisplayMode::Never:
      return false;
    case AlphaDisplayMode::Auto:
      return SanitizeUnit(color.alpha, 1.0F) < (254.5F / 255.0F);
  }
  return false;
}

std::uint8_t ToByte(float unit) noexcept {
  const float clamped = SanitizeUnit(unit);
  return static_cast<std::uint8_t>(std::lround(clamped * 255.0F));
}

std::string FormatTrimmedFloat(float value, int max_decimals) {
  char buffer[64];
  std::snprintf(buffer, sizeof(buffer), "%.*f", max_decimals, static_cast<double>(value));
  std::string out(buffer);
  if (out.find('.') != std::string::npos) {
    while (!out.empty() && out.back() == '0') {
      out.pop_back();
    }
    if (!out.empty() && out.back() == '.') {
      out.pop_back();
    }
  }
  if (out == "-0") {
    return "0";
  }
  return out;
}

std::string_view TrimAscii(std::string_view text) noexcept {
  while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front()))) {
    text.remove_prefix(1);
  }
  while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) {
    text.remove_suffix(1);
  }
  return text;
}

int HexDigitValue(char ch) noexcept {
  if (ch >= '0' && ch <= '9') {
    return ch - '0';
  }
  if (ch >= 'a' && ch <= 'f') {
    return 10 + (ch - 'a');
  }
  if (ch >= 'A' && ch <= 'F') {
    return 10 + (ch - 'A');
  }
  return -1;
}

std::string ToLowerAscii(std::string_view text) {
  std::string out;
  out.reserve(text.size());
  for (char ch : text) {
    out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
  }
  return out;
}

struct ParsedNumberToken {
  float value = 0.0F;
  std::string_view suffix;
};

std::optional<ParsedNumberToken> ParseNumberWithSuffix(std::string_view token) noexcept {
  token = TrimAscii(token);
  if (token.empty()) {
    return std::nullopt;
  }

  std::size_t idx = 0;
  if (token[idx] == '+' || token[idx] == '-') {
    ++idx;
  }
  bool has_digits = false;
  while (idx < token.size() && std::isdigit(static_cast<unsigned char>(token[idx]))) {
    has_digits = true;
    ++idx;
  }
  if (idx < token.size() && token[idx] == '.') {
    ++idx;
    while (idx < token.size() && std::isdigit(static_cast<unsigned char>(token[idx]))) {
      has_digits = true;
      ++idx;
    }
  }
  if (!has_digits) {
    return std::nullopt;
  }
  if (idx < token.size() && (token[idx] == 'e' || token[idx] == 'E')) {
    std::size_t exp_idx = idx + 1;
    if (exp_idx < token.size() && (token[exp_idx] == '+' || token[exp_idx] == '-')) {
      ++exp_idx;
    }
    std::size_t exp_digits = 0;
    while (exp_idx < token.size() && std::isdigit(static_cast<unsigned char>(token[exp_idx]))) {
      ++exp_idx;
      ++exp_digits;
    }
    if (exp_digits > 0) {
      idx = exp_idx;
    }
  }

  double parsed = 0.0;
  const char* begin = token.data();
  const char* end = token.data() + idx;
  const auto result = std::from_chars(begin, end, parsed);
  if (result.ec != std::errc{} || result.ptr != end || !std::isfinite(parsed)) {
    return std::nullopt;
  }

  return ParsedNumberToken{
      .value = static_cast<float>(parsed),
      .suffix = token.substr(idx),
  };
}

std::optional<float> ParseAlphaToken(std::string_view token) noexcept {
  const auto parsed = ParseNumberWithSuffix(token);
  if (!parsed) {
    return std::nullopt;
  }
  if (parsed->suffix.empty()) {
    return std::clamp(parsed->value, 0.0F, 1.0F);
  }
  if (parsed->suffix == "%") {
    return std::clamp(parsed->value / 100.0F, 0.0F, 1.0F);
  }
  return std::nullopt;
}

std::optional<float> ParseAngleDegrees(std::string_view token) noexcept {
  const auto parsed = ParseNumberWithSuffix(token);
  if (!parsed) {
    return std::nullopt;
  }
  if (parsed->suffix.empty() || parsed->suffix == "deg") {
    return NormalizeHue(parsed->value);
  }
  if (parsed->suffix == "rad") {
    return NormalizeHue(parsed->value * kRadToDeg);
  }
  if (parsed->suffix == "grad") {
    return NormalizeHue(parsed->value * 0.9F);
  }
  if (parsed->suffix == "turn") {
    return NormalizeHue(parsed->value * 360.0F);
  }
  return std::nullopt;
}

struct FunctionCallTokens {
  std::vector<std::string_view> channels;
  std::optional<std::string_view> alpha;
};

std::optional<FunctionCallTokens> SplitCssColorArgs(std::string_view inner) {
  inner = TrimAscii(inner);
  if (inner.empty()) {
    return std::nullopt;
  }

  FunctionCallTokens out;
  const std::size_t slash_pos = inner.find('/');
  if (slash_pos != std::string_view::npos) {
    if (inner.find('/', slash_pos + 1) != std::string_view::npos) {
      return std::nullopt;
    }
    const std::string_view alpha_part = TrimAscii(inner.substr(slash_pos + 1));
    if (alpha_part.empty()) {
      return std::nullopt;
    }
    out.alpha = alpha_part;
    inner = TrimAscii(inner.substr(0, slash_pos));
  }

  const bool has_comma = inner.find(',') != std::string_view::npos;
  if (has_comma) {
    if (out.alpha.has_value()) {
      return std::nullopt;
    }
    std::size_t start = 0;
    while (start <= inner.size()) {
      const std::size_t comma = inner.find(',', start);
      const std::string_view part =
          TrimAscii(comma == std::string_view::npos ? inner.substr(start) : inner.substr(start, comma - start));
      if (part.empty()) {
        return std::nullopt;
      }
      out.channels.push_back(part);
      if (comma == std::string_view::npos) {
        break;
      }
      start = comma + 1;
    }
    if (out.channels.size() == 4) {
      out.alpha = out.channels.back();
      out.channels.pop_back();
    }
  } else {
    std::size_t idx = 0;
    while (idx < inner.size()) {
      while (idx < inner.size() && std::isspace(static_cast<unsigned char>(inner[idx]))) {
        ++idx;
      }
      const std::size_t start = idx;
      while (idx < inner.size() && !std::isspace(static_cast<unsigned char>(inner[idx]))) {
        ++idx;
      }
      if (idx > start) {
        out.channels.push_back(inner.substr(start, idx - start));
      }
    }
  }

  if (out.channels.size() != 3) {
    return std::nullopt;
  }
  return out;
}

std::optional<ColorParseResult> ParseRgbFunction(std::string_view inner) noexcept {
  const auto tokens = SplitCssColorArgs(inner);
  if (!tokens) {
    return std::nullopt;
  }
  std::array<float, 3> rgb{};
  for (std::size_t i = 0; i < 3; ++i) {
    const auto parsed = ParseNumberWithSuffix(tokens->channels[i]);
    if (!parsed) {
      return std::nullopt;
    }
    if (parsed->suffix.empty()) {
      rgb[i] = std::clamp(parsed->value / 255.0F, 0.0F, 1.0F);
    } else if (parsed->suffix == "%") {
      rgb[i] = std::clamp(parsed->value / 100.0F, 0.0F, 1.0F);
    } else {
      return std::nullopt;
    }
  }

  float alpha = 1.0F;
  if (tokens->alpha.has_value()) {
    const auto parsed_alpha = ParseAlphaToken(*tokens->alpha);
    if (!parsed_alpha) {
      return std::nullopt;
    }
    alpha = *parsed_alpha;
  }

  return ColorParseResult{
      .color = Color{rgb[0], rgb[1], rgb[2], alpha},
      .detected_format = ColorFormat::Rgb,
      .has_alpha = tokens->alpha.has_value(),
  };
}

std::optional<ColorParseResult> ParseHslFunction(std::string_view inner) noexcept {
  const auto tokens = SplitCssColorArgs(inner);
  if (!tokens) {
    return std::nullopt;
  }
  const auto hue = ParseAngleDegrees(tokens->channels[0]);
  const auto sat = ParseNumberWithSuffix(tokens->channels[1]);
  const auto light = ParseNumberWithSuffix(tokens->channels[2]);
  if (!hue || !sat || !light) {
    return std::nullopt;
  }
  if ((sat->suffix != "%" && !sat->suffix.empty()) || (light->suffix != "%" && !light->suffix.empty())) {
    return std::nullopt;
  }
  const float s = std::clamp(sat->suffix == "%" || sat->value > 1.0F ? sat->value / 100.0F : sat->value, 0.0F, 1.0F);
  const float l =
      std::clamp(light->suffix == "%" || light->value > 1.0F ? light->value / 100.0F : light->value, 0.0F, 1.0F);

  float alpha = 1.0F;
  if (tokens->alpha.has_value()) {
    const auto parsed_alpha = ParseAlphaToken(*tokens->alpha);
    if (!parsed_alpha) {
      return std::nullopt;
    }
    alpha = *parsed_alpha;
  }

  return ColorParseResult{
      .color = FromHsl(HslColor{.h = *hue, .s = s, .l = l, .a = alpha}),
      .detected_format = ColorFormat::Hsl,
      .has_alpha = tokens->alpha.has_value(),
  };
}

std::optional<ColorParseResult> ParseOklchFunction(std::string_view inner) noexcept {
  const auto tokens = SplitCssColorArgs(inner);
  if (!tokens) {
    return std::nullopt;
  }
  const auto lightness = ParseNumberWithSuffix(tokens->channels[0]);
  const auto chroma = ParseNumberWithSuffix(tokens->channels[1]);
  const auto hue = ParseAngleDegrees(tokens->channels[2]);
  if (!lightness || !chroma || !hue) {
    return std::nullopt;
  }

  float l = 0.0F;
  if (lightness->suffix == "%") {
    l = std::clamp(lightness->value / 100.0F, 0.0F, 1.0F);
  } else if (lightness->suffix.empty()) {
    l = std::clamp(lightness->value, 0.0F, 1.0F);
  } else {
    return std::nullopt;
  }

  float c = 0.0F;
  if (chroma->suffix == "%") {
    c = std::max(0.0F, (chroma->value / 100.0F) * 0.4F);
  } else if (chroma->suffix.empty()) {
    c = std::max(0.0F, chroma->value);
  } else {
    return std::nullopt;
  }

  float alpha = 1.0F;
  if (tokens->alpha.has_value()) {
    const auto parsed_alpha = ParseAlphaToken(*tokens->alpha);
    if (!parsed_alpha) {
      return std::nullopt;
    }
    alpha = *parsed_alpha;
  }

  return ColorParseResult{
      .color = FromOklch(OklchColor{.l = l, .c = c, .h = *hue, .alpha = alpha}),
      .detected_format = ColorFormat::Oklch,
      .has_alpha = tokens->alpha.has_value(),
  };
}

} // namespace

float NormalizeHue(float degrees) noexcept {
  if (!std::isfinite(degrees)) {
    return 0.0F;
  }
  float wrapped = std::fmod(degrees, 360.0F);
  if (wrapped < 0.0F) {
    wrapped += 360.0F;
  }
  if (wrapped >= 360.0F || wrapped == -0.0F) {
    wrapped = 0.0F;
  }
  return wrapped;
}

Color ClampColor(Color color) noexcept {
  return Color{
      SanitizeUnit(color.red),
      SanitizeUnit(color.green),
      SanitizeUnit(color.blue),
      SanitizeUnit(color.alpha, 1.0F),
  };
}

LinearSrgb ToLinearSrgb(Color srgb) noexcept {
  return LinearSrgb{
      .r = SrgbChannelToLinear(srgb.red),
      .g = SrgbChannelToLinear(srgb.green),
      .b = SrgbChannelToLinear(srgb.blue),
      .a = SanitizeUnit(srgb.alpha, 1.0F),
  };
}

Color FromLinearSrgb(LinearSrgb linear) noexcept {
  return Color{
      LinearChannelToSrgb(linear.r),
      LinearChannelToSrgb(linear.g),
      LinearChannelToSrgb(linear.b),
      SanitizeUnit(linear.a, 1.0F),
  };
}

HsvColor ToHsv(Color srgb, float preserve_hue) noexcept {
  const Color c = ClampColor(srgb);
  const float max_v = std::max({c.red, c.green, c.blue});
  const float min_v = std::min({c.red, c.green, c.blue});
  const float delta = max_v - min_v;

  float hue = NormalizeHue(preserve_hue);
  if (delta > kAchromaticEpsilon) {
    if (max_v == c.red) {
      hue = 60.0F * std::fmod((c.green - c.blue) / delta, 6.0F);
    } else if (max_v == c.green) {
      hue = 60.0F * (((c.blue - c.red) / delta) + 2.0F);
    } else {
      hue = 60.0F * (((c.red - c.green) / delta) + 4.0F);
    }
    hue = NormalizeHue(hue);
  }

  const float sat = max_v > kAchromaticEpsilon ? (delta / max_v) : 0.0F;
  return HsvColor{
      .h = hue,
      .s = std::clamp(sat, 0.0F, 1.0F),
      .v = std::clamp(max_v, 0.0F, 1.0F),
      .a = c.alpha,
  };
}

Color FromHsv(HsvColor hsv) noexcept {
  const float h = NormalizeHue(hsv.h);
  const float s = SanitizeUnit(hsv.s);
  const float v = SanitizeUnit(hsv.v);
  const float a = SanitizeUnit(hsv.a, 1.0F);

  const float chroma = v * s;
  const float sector = h / 60.0F;
  const float x = chroma * (1.0F - std::fabs(std::fmod(sector, 2.0F) - 1.0F));
  const float m = v - chroma;

  float r = 0.0F;
  float g = 0.0F;
  float b = 0.0F;
  if (sector < 1.0F) {
    r = chroma;
    g = x;
  } else if (sector < 2.0F) {
    r = x;
    g = chroma;
  } else if (sector < 3.0F) {
    g = chroma;
    b = x;
  } else if (sector < 4.0F) {
    g = x;
    b = chroma;
  } else if (sector < 5.0F) {
    r = x;
    b = chroma;
  } else {
    r = chroma;
    b = x;
  }

  return Color{
      std::clamp(r + m, 0.0F, 1.0F),
      std::clamp(g + m, 0.0F, 1.0F),
      std::clamp(b + m, 0.0F, 1.0F),
      a,
  };
}

HslColor ToHsl(Color srgb, float preserve_hue) noexcept {
  const Color c = ClampColor(srgb);
  const float max_v = std::max({c.red, c.green, c.blue});
  const float min_v = std::min({c.red, c.green, c.blue});
  const float delta = max_v - min_v;
  const float lightness = 0.5F * (max_v + min_v);

  float hue = NormalizeHue(preserve_hue);
  float sat = 0.0F;
  if (delta > kAchromaticEpsilon) {
    if (max_v == c.red) {
      hue = 60.0F * std::fmod((c.green - c.blue) / delta, 6.0F);
    } else if (max_v == c.green) {
      hue = 60.0F * (((c.blue - c.red) / delta) + 2.0F);
    } else {
      hue = 60.0F * (((c.red - c.green) / delta) + 4.0F);
    }
    hue = NormalizeHue(hue);

    const float denom = 1.0F - std::fabs(2.0F * lightness - 1.0F);
    sat = denom > kAchromaticEpsilon ? (delta / denom) : 0.0F;
  }

  return HslColor{
      .h = hue,
      .s = std::clamp(sat, 0.0F, 1.0F),
      .l = std::clamp(lightness, 0.0F, 1.0F),
      .a = c.alpha,
  };
}

Color FromHsl(HslColor hsl) noexcept {
  const float h = NormalizeHue(hsl.h);
  const float s = SanitizeUnit(hsl.s);
  const float l = SanitizeUnit(hsl.l);
  const float a = SanitizeUnit(hsl.a, 1.0F);

  const float chroma = (1.0F - std::fabs(2.0F * l - 1.0F)) * s;
  const float sector = h / 60.0F;
  const float x = chroma * (1.0F - std::fabs(std::fmod(sector, 2.0F) - 1.0F));
  const float m = l - 0.5F * chroma;

  float r = 0.0F;
  float g = 0.0F;
  float b = 0.0F;
  if (sector < 1.0F) {
    r = chroma;
    g = x;
  } else if (sector < 2.0F) {
    r = x;
    g = chroma;
  } else if (sector < 3.0F) {
    g = chroma;
    b = x;
  } else if (sector < 4.0F) {
    g = x;
    b = chroma;
  } else if (sector < 5.0F) {
    r = x;
    b = chroma;
  } else {
    r = chroma;
    b = x;
  }

  return Color{
      std::clamp(r + m, 0.0F, 1.0F),
      std::clamp(g + m, 0.0F, 1.0F),
      std::clamp(b + m, 0.0F, 1.0F),
      a,
  };
}

OklabColor ToOklab(Color srgb) noexcept {
  const LinearSrgb lin = ToLinearSrgb(srgb);
  const float l = 0.4122214708F * lin.r + 0.5363325363F * lin.g + 0.0514459929F * lin.b;
  const float m = 0.2119034982F * lin.r + 0.6806995451F * lin.g + 0.1073969566F * lin.b;
  const float s = 0.0883024619F * lin.r + 0.2817188376F * lin.g + 0.6299787005F * lin.b;

  const float l_ = std::cbrt(std::max(0.0F, l));
  const float m_ = std::cbrt(std::max(0.0F, m));
  const float s_ = std::cbrt(std::max(0.0F, s));

  return OklabColor{
      .l = std::clamp(0.2104542553F * l_ + 0.7936177850F * m_ - 0.0040720468F * s_, 0.0F, 1.0F),
      .a = 1.9779984951F * l_ - 2.4285922050F * m_ + 0.4505937099F * s_,
      .b = 0.0259040371F * l_ + 0.7827717662F * m_ - 0.8086757660F * s_,
      .alpha = lin.a,
  };
}

Color FromOklab(OklabColor oklab) noexcept {
  return FromLinearSrgb(OklabToLinearSrgbRaw(oklab));
}

OklchColor ToOklch(Color srgb, float preserve_hue) noexcept {
  const OklabColor lab = ToOklab(srgb);
  const float chroma = std::hypot(lab.a, lab.b);
  float hue = NormalizeHue(preserve_hue);
  if (chroma > 1e-5F) {
    hue = NormalizeHue(std::atan2(lab.b, lab.a) * kRadToDeg);
  }
  return OklchColor{
      .l = lab.l,
      .c = chroma,
      .h = hue,
      .alpha = lab.alpha,
  };
}

bool IsInSrgbGamut(OklchColor oklch, float epsilon) noexcept {
  if (!std::isfinite(oklch.l) || !std::isfinite(oklch.c) || !std::isfinite(oklch.h)) {
    return false;
  }
  if (oklch.l < -epsilon || oklch.l > 1.0F + epsilon || oklch.c < -epsilon) {
    return false;
  }
  const float tol = std::isfinite(epsilon) ? std::max(0.0F, epsilon) : 0.0F;
  const LinearSrgb lin = OklabToLinearSrgbRaw(OklchToOklab(oklch));
  return lin.r >= -tol && lin.r <= 1.0F + tol &&
         lin.g >= -tol && lin.g <= 1.0F + tol &&
         lin.b >= -tol && lin.b <= 1.0F + tol;
}

float MaxSrgbChroma(float lightness, float hue_degrees) noexcept {
  const float l = SanitizeUnit(lightness);
  if (l <= 0.0F || l >= 1.0F) {
    return 0.0F;
  }
  const float h = NormalizeHue(hue_degrees);
  float lo = 0.0F;
  float hi = kOklchMaxSearchChroma;
  for (int i = 0; i < 20; ++i) {
    const float mid = 0.5F * (lo + hi);
    if (IsInSrgbGamut(OklchColor{.l = l, .c = mid, .h = h, .alpha = 1.0F}, 0.0F)) {
      lo = mid;
    } else {
      hi = mid;
    }
  }
  return lo;
}

OklchColor ClampChromaToSrgb(OklchColor oklch) noexcept {
  const float l = SanitizeUnit(oklch.l);
  const float h = NormalizeHue(oklch.h);
  const float a = SanitizeUnit(oklch.alpha, 1.0F);
  float c = std::isfinite(oklch.c) ? std::max(0.0F, oklch.c) : 0.0F;

  if (l <= 0.0F || l >= 1.0F) {
    return OklchColor{.l = l, .c = 0.0F, .h = h, .alpha = a};
  }
  if (IsInSrgbGamut(OklchColor{.l = l, .c = c, .h = h, .alpha = a}, 1e-6F)) {
    return OklchColor{.l = l, .c = c, .h = h, .alpha = a};
  }

  float lo = 0.0F;
  float hi = std::min(c, kOklchMaxSearchChroma);
  for (int i = 0; i < 20; ++i) {
    const float mid = 0.5F * (lo + hi);
    if (IsInSrgbGamut(OklchColor{.l = l, .c = mid, .h = h, .alpha = a}, 0.0F)) {
      lo = mid;
    } else {
      hi = mid;
    }
  }
  return OklchColor{.l = l, .c = lo, .h = h, .alpha = a};
}

Color FromOklch(OklchColor oklch) noexcept {
  const OklchColor mapped = ClampChromaToSrgb(oklch);
  return FromOklab(OklchToOklab(mapped));
}

std::string FormatHex(Color color, FormatOptions options) {
  const Color c = ClampColor(color);
  const std::uint8_t r = ToByte(c.red);
  const std::uint8_t g = ToByte(c.green);
  const std::uint8_t b = ToByte(c.blue);
  const std::uint8_t a = ToByte(c.alpha);
  const bool emit_alpha = ShouldEmitAlpha(c, options.alpha);

  char buffer[16];
  const char* prefix = options.include_hash_prefix ? "#" : "";
  if (emit_alpha) {
    const char* fmt = options.uppercase_hex ? "%s%02X%02X%02X%02X" : "%s%02x%02x%02x%02x";
    std::snprintf(buffer, sizeof(buffer), fmt, prefix, r, g, b, a);
  } else {
    const char* fmt = options.uppercase_hex ? "%s%02X%02X%02X" : "%s%02x%02x%02x";
    std::snprintf(buffer, sizeof(buffer), fmt, prefix, r, g, b);
  }
  return std::string(buffer);
}

std::string FormatRgb(Color color, FormatOptions options) {
  const Color c = ClampColor(color);
  const int r = ToByte(c.red);
  const int g = ToByte(c.green);
  const int b = ToByte(c.blue);
  if (ShouldEmitAlpha(c, options.alpha)) {
    return "rgba(" + std::to_string(r) + ", " + std::to_string(g) + ", " + std::to_string(b) + ", " +
           FormatTrimmedFloat(c.alpha, 2) + ")";
  }
  return "rgb(" + std::to_string(r) + ", " + std::to_string(g) + ", " + std::to_string(b) + ")";
}

std::string FormatHsl(Color color, FormatOptions options) {
  const Color c = ClampColor(color);
  const HslColor hsl = ToHsl(c);
  const int h = static_cast<int>(std::lround(hsl.h)) % 360;
  const int s = static_cast<int>(std::lround(hsl.s * 100.0F));
  const int l = static_cast<int>(std::lround(hsl.l * 100.0F));
  if (ShouldEmitAlpha(c, options.alpha)) {
    return "hsla(" + std::to_string(h) + ", " + std::to_string(s) + "%, " + std::to_string(l) + "%, " +
           FormatTrimmedFloat(c.alpha, 2) + ")";
  }
  return "hsl(" + std::to_string(h) + ", " + std::to_string(s) + "%, " + std::to_string(l) + "%)";
}

std::string FormatOklch(Color color, FormatOptions options) {
  const Color c = ClampColor(color);
  const OklchColor oklch = ToOklch(c);
  const std::string l = FormatTrimmedFloat(oklch.l * 100.0F, 1) + "%";
  const std::string ch = FormatTrimmedFloat(oklch.c, 3);
  const std::string h = FormatTrimmedFloat(oklch.h, 1);
  if (ShouldEmitAlpha(c, options.alpha)) {
    return "oklch(" + l + " " + ch + " " + h + " / " + FormatTrimmedFloat(c.alpha, 2) + ")";
  }
  return "oklch(" + l + " " + ch + " " + h + ")";
}

std::string FormatColor(Color color, ColorFormat format, FormatOptions options) {
  switch (format) {
    case ColorFormat::Hex:
      return FormatHex(color, options);
    case ColorFormat::Rgb:
      return FormatRgb(color, options);
    case ColorFormat::Hsl:
      return FormatHsl(color, options);
    case ColorFormat::Oklch:
      return FormatOklch(color, options);
  }
  return FormatHex(color, options);
}

std::optional<Color> ParseHex(std::string_view text) noexcept {
  text = TrimAscii(text);
  if (text.empty()) {
    return std::nullopt;
  }
  if (text.front() == '#') {
    text.remove_prefix(1);
  }
  if (text.size() != 3 && text.size() != 4 && text.size() != 6 && text.size() != 8) {
    return std::nullopt;
  }

  std::array<int, 8> digits{};
  for (std::size_t i = 0; i < text.size(); ++i) {
    const int d = HexDigitValue(text[i]);
    if (d < 0) {
      return std::nullopt;
    }
    digits[i] = d;
  }

  if (text.size() == 3 || text.size() == 4) {
    const float r = static_cast<float>(digits[0] * 17) / 255.0F;
    const float g = static_cast<float>(digits[1] * 17) / 255.0F;
    const float b = static_cast<float>(digits[2] * 17) / 255.0F;
    const float a = text.size() == 4 ? static_cast<float>(digits[3] * 17) / 255.0F : 1.0F;
    return Color{r, g, b, a};
  }

  const float r = static_cast<float>((digits[0] << 4) | digits[1]) / 255.0F;
  const float g = static_cast<float>((digits[2] << 4) | digits[3]) / 255.0F;
  const float b = static_cast<float>((digits[4] << 4) | digits[5]) / 255.0F;
  const float a = text.size() == 8 ? static_cast<float>((digits[6] << 4) | digits[7]) / 255.0F : 1.0F;
  return Color{r, g, b, a};
}

std::optional<ColorParseResult> ParseColor(std::string_view text) noexcept {
  text = TrimAscii(text);
  if (text.empty()) {
    return std::nullopt;
  }

  if (const auto hex = ParseHex(text)) {
    std::string_view bare = text.front() == '#' ? text.substr(1) : text;
    return ColorParseResult{
        .color = *hex,
        .detected_format = ColorFormat::Hex,
        .has_alpha = bare.size() == 4 || bare.size() == 8,
    };
  }

  const std::size_t open = text.find('(');
  if (open == std::string_view::npos || text.back() != ')') {
    return std::nullopt;
  }
  const std::string func = ToLowerAscii(TrimAscii(text.substr(0, open)));
  const std::string_view inner = text.substr(open + 1, text.size() - open - 2);

  if (func == "rgb" || func == "rgba") {
    return ParseRgbFunction(inner);
  }
  if (func == "hsl" || func == "hsla") {
    return ParseHslFunction(inner);
  }
  if (func == "oklch") {
    return ParseOklchFunction(inner);
  }
  return std::nullopt;
}

float RelativeLuminance(Color color) noexcept {
  const LinearSrgb lin = ToLinearSrgb(color);
  return 0.2126F * lin.r + 0.7152F * lin.g + 0.0722F * lin.b;
}

float ContrastRatio(Color foreground, Color background) noexcept {
  const Color bg = ClampColor(background);
  const Color fg = ClampColor(foreground);
  const Color composited{
      fg.red * fg.alpha + bg.red * (1.0F - fg.alpha),
      fg.green * fg.alpha + bg.green * (1.0F - fg.alpha),
      fg.blue * fg.alpha + bg.blue * (1.0F - fg.alpha),
      1.0F,
  };
  const float l1 = RelativeLuminance(composited);
  const float l2 = RelativeLuminance(bg);
  const float lighter = std::max(l1, l2);
  const float darker = std::min(l1, l2);
  return (lighter + 0.05F) / (darker + 0.05F);
}

Color PickContrastingColor(Color background, Color dark, Color light) noexcept {
  const float dark_ratio = ContrastRatio(dark, background);
  const float light_ratio = ContrastRatio(light, background);
  return light_ratio >= dark_ratio ? light : dark;
}

} // namespace huxerui::colorpicker
