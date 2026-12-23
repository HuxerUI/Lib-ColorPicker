#include <huxerui/colorpicker.h>
#include <huxerui/huxerui.h>
#include <huxerui/testing/ui_test.h>

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace huxerui;
using huxerui::testing::UiDragOptions;
using huxerui::testing::UiSelector;
using huxerui::testing::UiSemanticSelector;
using huxerui::testing::UiTest;
using huxerui::testing::UiTestOptions;
namespace cp = huxerui::colorpicker;

namespace {

void Check(bool condition, const char* message) {
  if (!condition) {
    throw std::runtime_error(message);
  }
}

bool Near(float a, float b, float eps = 0.05F) {
  return std::fabs(a - b) <= eps;
}

UiTestOptions DefaultViewport() {
  return {.viewport = {640.0F, 640.0F}};
}

struct AreaCapture {
  Color latest = Color::Black();
  int started = 0;
  int changed = 0;
  int committed = 0;
};

AreaCapture* g_area_capture = nullptr;

[[huxerui::composable]] View AreaTestRoot() {
  AreaCapture* capture = g_area_capture;
  const auto color = UseState(Color::Rgb(0, 0, 0));
  return HuxerTheme{
      Column{
          cp::ColorArea(color)
              .Model(cp::ColorSpaceModel::Hsv)
              .Hue(240.0F)
              .Label("Primary plane")
              .OnStarted([capture](Color) { ++capture->started; })
              .OnChanged([capture, color](Color next) {
                ++capture->changed;
                capture->latest = next;
                color = next;
              })
              .OnCommitted([capture](Color final_color) {
                ++capture->committed;
                capture->latest = final_color;
              })
              .Key("area")
              .With(Frame{.width = 200.0F, .height = 200.0F}),
      }.With(Padding(16.0F), CrossAlign(CrossAxisAlignment::Start)),
  };
}

void TestColorAreaPointerAndKeyboard() {
  AreaCapture capture;
  g_area_capture = &capture;
  const Application app(AreaTestRoot, {.show_debug_overlay = false});
  UiTest ui(app, DefaultViewport());

  const auto bounds = ui.Find(UiSelector::Key("area")).One().bounds;
  const Point top_right{bounds.x + bounds.width - 2.0F, bounds.y + 2.0F};
  const Point center{bounds.x + bounds.width * 0.5F, bounds.y + bounds.height * 0.5F};

  ui.Drag(center, top_right, UiDragOptions{});
  Check(capture.started >= 1 && capture.changed >= 2 && capture.committed == 1,
        "ColorArea drag lifecycle events failed");
  Check(capture.latest.blue > 0.9F && capture.latest.red < 0.1F,
        "ColorArea top-right at hue 240 should be saturated blue");

  ui.FindSemantics(UiSemanticSelector::Label("Primary plane"))
      .PerformSemanticAction(SemanticAction{SemanticActionKind::Focus, {}});
  const int commits_before_key = capture.committed;
  ui.PressKey(Key::Home);
  Check(capture.committed == commits_before_key + 1, "ColorArea Home key should commit");
  Check(Near(capture.latest.red, capture.latest.blue, 0.08F), "ColorArea Home key should reset saturation to 0");

  ui.FindSemantics(UiSemanticSelector::Label("Primary plane"))
      .PerformSemanticAction(SemanticAction{SemanticActionKind::SetValue, 50.0});
  Check(capture.committed == commits_before_key + 2, "ColorArea semantic SetValue should commit");
}

struct SliderCapture {
  float current_hue = 0.0F;
  Color current_color = Color::Rgb(31, 111, 235, 1.0F);
  int hue_commits = 0;
  int alpha_commits = 0;
  int red_commits = 0;
};

SliderCapture* g_slider_capture = nullptr;

[[huxerui::composable]] View SlidersTestRoot() {
  SliderCapture* capture = g_slider_capture;
  const auto hue = UseState(0.0F);
  const auto color = UseState(Color::Rgb(31, 111, 235, 1.0F));
  return HuxerTheme{
      Column{
          cp::HueSlider(hue)
              .Label("Hue track")
              .OnChanged([capture, hue](float next) {
                capture->current_hue = next;
                hue = next;
              })
              .OnCommitted([capture](float final_h) {
                capture->current_hue = final_h;
                ++capture->hue_commits;
              })
              .Key("hue")
              .With(Frame{.width = 240.0F}),
          cp::AlphaSlider(color)
              .Label("Alpha track")
              .OnChanged([capture, color](Color next) {
                capture->current_color = next;
                color = next;
              })
              .OnCommitted([capture](Color final_c) {
                capture->current_color = final_c;
                ++capture->alpha_commits;
              })
              .Key("alpha")
              .With(Frame{.width = 240.0F}),
          cp::ColorChannelSlider(color, cp::ColorChannel::Red)
              .Label("Red channel")
              .OnChanged([capture, color](Color next) {
                capture->current_color = next;
                color = next;
              })
              .OnCommitted([capture](Color final_c) {
                capture->current_color = final_c;
                ++capture->red_commits;
              })
              .Key("red")
              .With(Frame{.width = 240.0F}),
      }.With(Spacing(12.0F), Padding(16.0F), CrossAlign(CrossAxisAlignment::Start)),
  };
}

void TestHueAndAlphaAndChannelSliders() {
  SliderCapture capture;
  g_slider_capture = &capture;
  const Application app(SlidersTestRoot, {.show_debug_overlay = false});
  UiTest ui(app, DefaultViewport());

  const auto hue_node = ui.FindSemantics(UiSemanticSelector::Label("Hue track"));
  Check(hue_node.One().role == SemanticRole::Slider, "HueSlider must publish SemanticRole::Slider");
  hue_node.PerformSemanticAction(SemanticAction{SemanticActionKind::SetValue, 180.0});
  Check(capture.hue_commits == 1 && Near(capture.current_hue, 180.0F, 1.0F), "HueSlider semantic SetValue failed");

  const auto alpha_node = ui.FindSemantics(UiSemanticSelector::Label("Alpha track"));
  alpha_node.PerformSemanticAction(SemanticAction{SemanticActionKind::SetValue, 40.0});
  Check(capture.alpha_commits == 1 && Near(capture.current_color.alpha, 0.40F, 0.02F),
        "AlphaSlider semantic SetValue failed");

  const auto red_bounds = ui.Find(UiSelector::Key("red")).One().bounds;
  ui.Drag(Point{red_bounds.x + 12.0F, red_bounds.y + red_bounds.height * 0.5F},
          Point{red_bounds.x + red_bounds.width - 6.0F, red_bounds.y + red_bounds.height * 0.5F},
          UiDragOptions{});
  Check(capture.red_commits == 1 && capture.current_color.red > 0.9F, "ColorChannelSlider Red drag failed");
}

struct SwatchCapture {
  int swatch_clicks = 0;
  Color selected_color = Color::Black();
  int swatch_commits = 0;
  std::vector<cp::SwatchItem> palette;
};

SwatchCapture* g_swatch_capture = nullptr;

[[huxerui::composable]] View SwatchesTestRoot() {
  SwatchCapture* capture = g_swatch_capture;
  const auto picked = UseState(Color::Black());
  return HuxerTheme{
      Column{
          cp::ColorSwatch(picked)
              .ReferenceColor(Color::White())
              .Size(32.0F)
              .Label("Preview swatch")
              .OnClick([capture]() { ++capture->swatch_clicks; })
              .Key("swatch"),
          cp::ColorSwatches(capture->palette)
              .Selected(picked.Get())
              .Columns(2)
              .Label("Brand palette")
              .OnChanged([capture, picked](Color next) {
                capture->selected_color = next;
                picked = next;
              })
              .OnCommitted([capture](Color final_c) {
                capture->selected_color = final_c;
                ++capture->swatch_commits;
              })
              .Key("grid"),
      }.With(Spacing(12.0F), Padding(16.0F), CrossAlign(CrossAxisAlignment::Start)),
  };
}

void TestSwatchAndSwatchesGrid() {
  SwatchCapture capture;
  capture.palette = {
      {Color::Rgb(239, 68, 68), "Crimson"},
      {Color::Rgb(34, 197, 94), "Emerald"},
      {Color::Rgb(31, 111, 235), "Cobalt"},
      {Color::Rgb(234, 179, 8), "Gold"},
  };
  g_swatch_capture = &capture;

  const Application app(SwatchesTestRoot, {.show_debug_overlay = false});
  UiTest ui(app, DefaultViewport());

  ui.Find(UiSelector::Key("swatch")).Tap();
  Check(capture.swatch_clicks == 1, "ColorSwatch OnClick did not trigger");

  const auto grid_sem = ui.FindSemantics(UiSemanticSelector::Label("Brand palette"));
  const SemanticNode grid_node = grid_sem.One();
  Check(grid_node.role == SemanticRole::Grid, "ColorSwatches must publish SemanticRole::Grid");
  Check(grid_node.collection.has_value() && grid_node.collection->item_count == 4,
        "ColorSwatches semantic collection count mismatch");

  ui.FindSemantics(UiSemanticSelector::Label("Cobalt"))
      .PerformSemanticAction(SemanticAction{SemanticActionKind::Activate, {}});
  Check(capture.swatch_commits == 1 && Near(capture.selected_color.blue, 235.0F / 255.0F, 0.02F),
        "ColorSwatches virtual cell Activate failed");

  grid_sem.PerformSemanticAction(SemanticAction{SemanticActionKind::Focus, {}});
  ui.PressKey(Key::End);
  ui.PressKey(Key::Enter);
  Check(capture.swatch_commits == 2 && Near(capture.selected_color.red, 234.0F / 255.0F, 0.02F) &&
            Near(capture.selected_color.green, 179.0F / 255.0F, 0.02F),
        "ColorSwatches keyboard End + Enter selection failed");
}

struct InputCapture {
  Color latest = Color::Rgb(31, 111, 235);
  cp::ColorFormat latest_format = cp::ColorFormat::Hex;
  int commits = 0;
  int cancels = 0;
};

InputCapture* g_input_capture = nullptr;

[[huxerui::composable]] View InputTestRoot() {
  InputCapture* capture = g_input_capture;
  const auto color = UseState(Color::Rgb(31, 111, 235));
  return HuxerTheme{
      Column{
          cp::ColorInput(color)
              .Label("Hex field")
              .OnChanged([capture, color](Color next) {
                capture->latest = next;
                color = next;
              })
              .OnCommitted([capture](Color final_c) {
                capture->latest = final_c;
                ++capture->commits;
              })
              .OnCanceled([capture]() { ++capture->cancels; })
              .OnFormatChanged([capture](cp::ColorFormat fmt) { capture->latest_format = fmt; })
              .Key("input"),
      }.With(Padding(16.0F), Frame{.width = 320.0F}),
  };
}

void TestColorInputFormatCycleAndValidation() {
  InputCapture capture;
  g_input_capture = &capture;
  const Application app(InputTestRoot, {.show_debug_overlay = false});
  UiTest ui(app, DefaultViewport());

  ui.Find(UiSelector::Text("HEX")).Tap();
  Check(capture.latest_format == cp::ColorFormat::Rgb, "ColorInput format button should cycle HEX -> RGB");

  const auto editor = ui.Find(UiSelector::Type<TextField>());
  editor.Tap();
  editor.ReplaceText("#22C55E");
  editor.Submit();
  Check(capture.commits >= 1 && Near(capture.latest.green, 197.0F / 255.0F, 0.02F),
        "ColorInput valid submission failed");

  editor.ReplaceText("not-a-color");
  ui.PressKey(Key::Escape);
  Check(capture.cancels == 1, "ColorInput Escape must emit Canceled");
}

struct PickerCapture {
  Color current = Color::Rgb(0, 128, 255);
  int eyedropper_requests = 0;
  int commits = 0;
  bool dark_theme = false;
};

PickerCapture* g_picker_capture = nullptr;

[[huxerui::composable]] View PickerTestRoot() {
  PickerCapture* capture = g_picker_capture;
  const auto color = UseState(Color::Rgb(0, 128, 255));
  View content = Column{
      cp::ColorPicker(color)
          .ColorSpace(cp::ColorSpaceModel::Hsv)
          .ShowAlpha(true)
          .ReferenceColor(Color::Rgb(255, 0, 0))
          .Swatches(cp::PresetPalettes::Basic())
          .SwatchColumns(8)
          .OnChanged([capture, color](Color next) {
            capture->current = next;
            color = next;
          })
          .OnCommitted([capture](Color final_c) {
            capture->current = final_c;
            ++capture->commits;
          })
          .OnEyedropperRequested([capture]() { ++capture->eyedropper_requests; })
          .Key("picker")
          .With(Frame{.width = 320.0F}),
  }.With(Padding(16.0F), CrossAlign(CrossAxisAlignment::Start));

  if (capture->dark_theme) {
    return HuxerDarkTheme(std::move(content));
  }
  return HuxerTheme(std::move(content));
}

void TestCompositeColorPickerHuePreservationAndThemes() {
  PickerCapture capture;
  capture.dark_theme = false;
  g_picker_capture = &capture;
  const Application light_app(PickerTestRoot, {.show_debug_overlay = false});
  UiTest ui_light(light_app, DefaultViewport());
  const auto snap_light = ui_light.CaptureSnapshot();

  const auto hue_before = ui_light.FindSemantics(UiSemanticSelector::Label("Hue")).One();
  Check(hue_before.range.has_value() && Near(static_cast<float>(hue_before.range->current), 210.0F, 2.0F),
        "Initial ColorPicker hue should match #0080FF (~210 deg)");

  const auto area_bounds = ui_light.FindSemantics(UiSemanticSelector::Label("Color area")).One().bounds;
  ui_light.Drag(Point{area_bounds.x + area_bounds.width * 0.5F, area_bounds.y + area_bounds.height * 0.5F},
                Point{area_bounds.x + 2.0F, area_bounds.y + area_bounds.height - 2.0F},
                UiDragOptions{});
  const auto hue_after_black = ui_light.FindSemantics(UiSemanticSelector::Label("Hue")).One();
  Check(hue_after_black.range.has_value() && Near(static_cast<float>(hue_after_black.range->current), 210.0F, 2.0F),
        "Dragging ColorArea to black must preserve active hue");

  ui_light.FindSemantics(UiSemanticSelector::Label("Pick color from screen"))
      .PerformSemanticAction(SemanticAction{SemanticActionKind::Activate, {}});
  Check(capture.eyedropper_requests == 1, "ColorPicker eyedropper hook did not fire");

  ui_light.FindSemantics(UiSemanticSelector::Label("Reset to reference color"))
      .PerformSemanticAction(SemanticAction{SemanticActionKind::Activate, {}});
  Check(capture.commits >= 1 && capture.current.red > 0.95F && capture.current.blue < 0.05F,
        "Clicking reference swatch should propose reverting to reference color");

  PickerCapture dark_capture;
  dark_capture.dark_theme = true;
  g_picker_capture = &dark_capture;
  const Application dark_app(PickerTestRoot, {.show_debug_overlay = false});
  UiTest ui_dark(dark_app, DefaultViewport());
  const auto snap_dark = ui_dark.CaptureSnapshot();
  Check(snap_light != snap_dark, "HuxerTheme and HuxerDarkTheme ColorPicker snapshots must differ");
}

} // namespace

int main() {
  const auto run = [](const char* name, void (*fn)()) {
    try {
      fn();
    } catch (const std::exception& ex) {
      throw std::runtime_error(std::string(name) + ": " + ex.what());
    }
  };
  try {
    run("TestColorAreaPointerAndKeyboard", TestColorAreaPointerAndKeyboard);
    run("TestHueAndAlphaAndChannelSliders", TestHueAndAlphaAndChannelSliders);
    run("TestSwatchAndSwatchesGrid", TestSwatchAndSwatchesGrid);
    run("TestColorInputFormatCycleAndValidation", TestColorInputFormatCycleAndValidation);
    run("TestCompositeColorPickerHuePreservationAndThemes", TestCompositeColorPickerHuePreservationAndThemes);
    std::cout << "colorpicker_ui_tests: all passed\n";
    return 0;
  } catch (const std::exception& ex) {
    std::cerr << "colorpicker_ui_tests failed: " << ex.what() << '\n';
    return 1;
  }
}
