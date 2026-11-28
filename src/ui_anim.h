#pragma once

// Motion for the immediate-mode shell. The interface re-draws from scratch every frame, so
// every transition is a pure function of wall-clock time plus a start time somebody
// remembered: easings here take a progress value, and the App keeps one small ledger of
// "when did this widget enter the screen" keyed by an integer.
//
// The room's taste: entrances are quick, small and settle hard. 120-240 ms, a few pixels of
// travel, ease-out cubic or a gentle overshoot. Nothing floats, nothing loops except
// instruments that represent a live system (the radar sweep, a breathing "affordable" mode).

#include <algorithm>
#include <cmath>

namespace sea::anim {

// --- Easings --------------------------------------------------------------- //

inline float clamp01(float t) { return std::clamp(t, 0.0f, 1.0f); }

inline float linear(float t) { return clamp01(t); }

/// Fast start, hard settle. The default entrance for plates and stacks.
inline float outCubic(float t) {
  t = clamp01(t);
  const float rest = 1.0f - t;
  return 1.0f - rest * rest * rest;
}

/// Even snappier head; good for chips and small indicators.
inline float outQuart(float t) {
  t = clamp01(t);
  const float rest = 1.0f - t;
  const float squared = rest * rest;
  return 1.0f - squared * squared;
}

/// A little overshoot past the destination before settling back. Use for things that
/// arrive with weight: modal plates, badges.
inline float outBack(float t, float overshoot = 1.35f) {
  t = clamp01(t);
  const float rest = t - 1.0f;
  return 1.0f + rest * rest * ((overshoot + 1.0f) * rest + overshoot);
}

/// A soft sine breath over the full run; use for hover shepherding, not entrances.
inline float inOutSine(float t) {
  t = clamp01(t);
  return 0.5f - 0.5f * std::cos(3.14159265f * t);
}

/// A one-shot taper from 1 to 0 that never goes negative; for anything fading out.
inline float fadeOut(float t) { return 1.0f - clamp01(t); }

/// A steady ping-pong between `low` and `high` over `periodMs`, for instruments that
/// represent a live machine: pulses, sweeps, the breathing of a live CTA.
inline float breathe(double nowMs, double periodMs, float low, float high) {
  if (periodMs <= 0.0) return high;
  const float phase = static_cast<float>(std::fmod(nowMs, periodMs) / periodMs);
  const float wobble = 0.5f - 0.5f * std::cos(6.283185f * phase);
  return low + (high - low) * wobble;
}

/// The deferred share of `progress` in [0,1]: 0 until `start01`, ramps to 1 by end01.
inline float window(float progress, float start01, float end01) {
  return clamp01((progress - start01) / std::max(0.0001f, end01 - start01));
}

}  // namespace sea::anim
