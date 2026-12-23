# Lib-ColorPicker

Lib-ColorPicker is a cross-platform C++20 color picker, palette, and color-space library for
[HuxerUI](https://github.com/HuxerUI/HuxerUI). It provides pure headless conversions across sRGB, linear sRGB, HSV,
HSL, Oklab, and OKLCH (with lightness- and hue-preserving sRGB gamut mapping), tolerant CSS/HEX parsing and
formatting, WCAG 2.1 contrast utilities, and a composable suite of strictly controlled, keyboard-accessible,
theme-aware UI components. Applications link `HuxerUI::ColorPicker` and use the `huxerui::colorpicker` namespace.

## Showcase

![Changing the hue updates a virtual card, RGB values, a nine-step tonal scale, and the contrast ratio for white text](docs/showcase/color-studio.webp)

Drag across the color plane and hue slider to try a new brand color on a virtual card.
Switch between **HSV**, **HSL**, and **OKLCH** while the tonal scale and white-text contrast update.

## Integration

Use CMake 3.20 or later with an installed HuxerUI SDK (`find_package(HuxerUI CONFIG REQUIRED)`), or use `mcpp`
with C++23 modules. No application installation hook or packaged resource bundle is required.

### CMake (Git tag)

Set `LIB_COLORPICKER_TAG` to a published [Lib-ColorPicker Git tag](https://github.com/HuxerUI/Lib-ColorPicker/tags).
Add this call after creating your application target with `huxerui_add_app(...)`.

```cmake
huxerui_use_library(my_app
    TARGET HuxerUI::ColorPicker
    URL "https://github.com/HuxerUI/Lib-ColorPicker.git"
    TAG "${LIB_COLORPICKER_TAG}"
)
```

### CMake (Git commit)

To pin a specific revision before or between tagged releases, pass the full 40-character commit SHA.

```cmake
huxerui_use_library(my_app
    TARGET HuxerUI::ColorPicker
    URL "https://github.com/HuxerUI/Lib-ColorPicker.git"
    COMMIT "<full-commit-sha>"
)
```

### mcpp (C++23 modules)

Declare the package dependency in `mcpp.toml`:

```toml
[dependencies]
huxerui.colorpicker = "0.1.0"
```

Import the module alongside `huxerui`:

```cpp
import huxerui;
import huxerui.colorpicker;
```

## Quick start

### Composite ColorPicker

```cpp
#include <huxerui/huxerui.h>
#include <huxerui/colorpicker.h>

using namespace huxerui;
namespace cp = huxerui::colorpicker;

[[huxerui::composable]]
View AccentEditor() {
  const auto color = UseState(Color::Rgb(31, 111, 235));
  const auto saved = UseState(Color::Rgb(31, 111, 235));

  return cp::ColorPicker(color)
      .ColorSpace(cp::ColorSpaceModel::Oklch)
      .ShowAlpha(true)
      .ReferenceColor(saved.Get())
      .Swatches(cp::PresetPalettes::Basic())
      .OnChanged([color](Color next) { color = next; })
      .OnCommitted([saved](Color final_color) { saved = final_color; });
}
```

### Composing atomic controls

Every section of `ColorPicker` is also exposed as an independent controlled component (`ColorArea`, `HueSlider`,
`AlphaSlider`, `ColorChannelSlider`, `ColorSwatch`, `ColorSwatches`, and `ColorInput`), so toolbars, node inspectors,
and popovers can assemble custom layouts:

```cpp
[[huxerui::composable]]
View InlinePalettePopover(State<Color> color, PopupHandle popup) {
  return cp::ColorSwatch(color)
      .Size(28.0F)
      .Label("Text highlight color")
      .OnClick([popup, color]() mutable {
        popup.Show([color]() -> View {
          return cp::ColorSwatches(cp::PresetPalettes::Pastel())
              .Selected(color.Get())
              .Columns(8)
              .OnCommitted([color](Color chosen) { color = chosen; });
        });
      });
}
```

### Headless color-space math

Include `<huxerui/colorpicker/color_space.h>` directly when only conversions, gamut mapping, parsing, formatting,
or WCAG contrast checks are required:

```cpp
#include <huxerui/colorpicker/color_space.h>

namespace cp = huxerui::colorpicker;

const auto parsed = cp::ParseColor("oklch(62% 0.21 255 / 0.9)");
if (parsed) {
  const std::string hex = cp::FormatHex(parsed->color);
  const float contrast = cp::ContrastRatio(parsed->color, huxerui::Color::White());
  const huxerui::Color fg = cp::PickContrastingColor(parsed->color);
}
```

### Optional eyedropper hook

Lib-ColorPicker intentionally avoids binding to platform screen-capture permissions or native desktop bridges.
Applications that provide a screen eyedropper (for example via `Lib-ScreenCapture`, `NSColorSampler`, XDG Desktop
Portal, or Web `EyeDropper`) can opt into the built-in trigger button through `OnEyedropperRequested()`:

```cpp
cp::ColorPicker(color)
    .OnChanged([color](Color next) { color.Set(next); })
    .OnEyedropperRequested([&]() { StartPlatformEyedropper(); });
```

### Theme styling

All components derive their defaults from the active `ThemeSpec` via `ColorPickerStyle::FromTheme()`, adapting
automatically to `HuxerTheme`, `HuxerDarkTheme`, `MaterialTheme`, and `MaterialDarkTheme`. Override defaults globally
via `ThemeDefinition::Set()`, locally via `ProvideEnvironment()`, or on a single control via `.Style(...)`:

```cpp
ThemeDefinition theme = HuxerDarkThemeDefinition();
auto style = cp::ColorPickerStyle::FromTheme(HuxerDarkThemeSpec());
style.area_height = 192.0F;
style.swatch_corner_radius = 6.0F;
theme.Set(style);
```

## Headers and API overview

| Header | Contents |
| --- | --- |
| [`<huxerui/colorpicker.h>`](include/huxerui/colorpicker.h) | Umbrella header exposing all color-space utilities, events, styles, atomic components, and `ColorPicker`. |
| [`<huxerui/colorpicker/color_space.h>`](include/huxerui/colorpicker/color_space.h) | Pure sRGB/LinearSrgb/HSV/HSL/Oklab/OKLCH models, gamut mapping, HEX/RGB/HSL/OKLCH formatting & parsing, and WCAG contrast helpers. |
| [`<huxerui/colorpicker/events.h>`](include/huxerui/colorpicker/events.h) | Controlled `ColorPickerEvents` (`Started`, `Changed`, `Committed`, `Canceled`, `FormatChanged`, `EyedropperRequested`) and `ColorChannelEvents`. |
| [`<huxerui/colorpicker/style.h>`](include/huxerui/colorpicker/style.h) | Environment-backed `ColorPickerStyle` and `ColorPickerStyle::FromTheme()`. |
| [`<huxerui/colorpicker/components.h>`](include/huxerui/colorpicker/components.h) | Atomic views (`ColorArea`, `HueSlider`, `AlphaSlider`, `ColorChannelSlider`, `ColorSwatch`, `ColorSwatches`, `ColorInput`) and `PresetPalettes`. |
| [`<huxerui/colorpicker/picker.h>`](include/huxerui/colorpicker/picker.h) | Composite `ColorPicker` view and `ColorPickerLayout`. |

## Keyboard and accessibility

- **`ColorArea`**: Focusable 2D plane supporting `Left`/`Right`/`Up`/`Down` (`1%` default, `10%` with `Shift`,
  `0.2%` with `Alt`/`Ctrl`), `PageUp`/`PageDown`, and `Home`/`End`, publishing `SemanticRole::Slider` with live
  formatted coordinates and `Increment`/`Decrement`/`SetValue` actions.
- **`HueSlider` / `AlphaSlider` / `ColorChannelSlider`**: Full arrow-key, `Shift` coarse-step, `PageUp`/`PageDown`,
  and `Home`/`End` control with `SemanticRole::Slider`, `SemanticRange`, and standard adjustment actions.
- **`ColorSwatches`**: Roving keyboard focus grid (`Left`/`Right`/`Up`/`Down`/`Home`/`End`, `Enter`/`Space` to
  commit) publishing `SemanticRole::Grid` and per-cell `SemanticRole::GridCell` virtual semantics.
- **`ColorInput`**: Outlined `TextField` with format cycling, live parsing, validation errors on invalid submissions,
  and `Escape` revert emitting `ColorPickerEvents::Canceled`.

## Platform support

Lib-ColorPicker is written in standard C++20 on top of HuxerUI's cross-platform drawing, bitmap, input, semantics,
and theme APIs, with zero platform-specific native dependencies.

| Platform | CMake (`HuxerUI::ColorPicker`) | mcpp (`huxerui.colorpicker`) | Automated tests |
| --- | --- | --- | --- |
| Windows | Supported | Supported | Color-space contract and `UiTest` interaction suites via `ctest` |
| Linux | Supported | Supported | Color-space contract and `UiTest` interaction suites via `ctest` |
| macOS | Supported | Supported | Color-space contract and `UiTest` interaction suites via `ctest` |
| Android | Supported | Supported | Cross-compiled native contract & `UiTest` binaries (`tests/run_android_tests.py`) |
| iOS | Supported | Supported | Cross-compiled simulator contract & `UiTest` binaries (`tests/run_ios_tests.sh`) |
| Web (Emscripten) | Supported | Supported | Compiled WASM contract & `UiTest` suites (`tests/web_runner.cjs`, `tests/web_tests.html`) |

## Preview and tests

On wide screens, choose **Advanced** to open the workbench with harmony swatches, alpha controls,
and the channel inspector. **Card preview** returns to the card with your selected color.

Run the interactive [preview app](examples/preview) from the repository root on any platform supported by your SDK:

```sh
huxerui run windows
```

### Running the test suite

Configure and run the desktop CMake test suite:

```sh
cmake -S . -B build -DHUXERUI_COLORPICKER_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

For Web (Emscripten), configure with `emcmake cmake -S . -B build-web -DHUXERUI_COLORPICKER_BUILD_TESTS=ON`, build,
and run `ctest --test-dir build-web --output-on-failure` (or open `tests/web_tests.html` served from `build-web/tests/`).
For Android and iOS Simulator cross-compiled test trees, run `tests/run_android_tests.py` or `tests/run_ios_tests.sh`.

## License

MIT License. See [LICENSE](LICENSE).
