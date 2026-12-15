#pragma once

/// @file
/// @brief Controlled event keys emitted by HuxerUI::ColorPicker components.
///
/// Every interactive control in this library follows HuxerUI's controlled-value pattern, mirroring
/// huxerui::SliderEvents: Started marks the beginning of an adjustment, Changed emits live candidate values
/// during dragging or editing, Committed emits the final proposal for undo history or persistence, and
/// Canceled signals an aborted interaction without mutating application-owned values.

#include <huxerui/color.h>
#include <huxerui/colorpicker/color_space.h>
#include <huxerui/event.h>

namespace huxerui::colorpicker {

/// @brief Event keys emitted by controlled Color-valued components (ColorPicker, ColorArea, AlphaSlider,
/// ColorChannelSlider, ColorSwatches, and ColorInput).
struct ColorPickerEvents {
  /// Begins an interactive adjustment with the currently displayed controlled color.
  struct Started : Event<void(Color)> {};

  /// Proposes a live candidate color during pointer drags, keyboard steps, or edits.
  struct Changed : Event<void(Color)> {};

  /// Proposes the final color when a pointer drag releases, a swatch is activated, a text edit is submitted,
  /// or an individual keyboard step completes.
  struct Committed : Event<void(Color)> {};

  /// Signals that an active pointer drag was canceled by the windowing system or an uncommitted text edit was
  /// dismissed with Escape.
  struct Canceled : Event<void()> {};

  /// Proposes a new active textual format when the user switches formats in ColorInput or ColorPicker.
  struct FormatChanged : Event<void(ColorFormat)> {};

  /// Signals that the user activated the optional eyedropper action button in ColorPicker.
  struct EyedropperRequested : Event<void()> {};
};

/// @brief Event keys emitted by floating-point scalar channel sliders such as HueSlider.
struct ColorChannelEvents {
  /// Begins an adjustment with the currently displayed scalar channel value.
  struct Started : Event<void(float)> {};

  /// Proposes a live candidate scalar channel value.
  struct Changed : Event<void(float)> {};

  /// Proposes the final scalar channel value when the adjustment completes.
  struct Committed : Event<void(float)> {};

  /// Signals that an active pointer adjustment was canceled.
  struct Canceled : Event<void()> {};
};

} // namespace huxerui::colorpicker
