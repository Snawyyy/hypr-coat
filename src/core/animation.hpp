#pragma once

#include <vector>
#include <memory>
#include <functional>
#include <cmath>

/**
 * Easing functions for animations.
 */
enum class EasingType {
  Linear,
  EaseIn,
  EaseOut,
  EaseInOut
};

/**
 * Single property animation.
 */
class Animation {
 public:
  Animation(float* target, float from, float to,
            int durationMs, EasingType easing = EasingType::EaseOut)
      : m_target(target), m_from(from), m_to(to),
        m_durationMs(durationMs), m_easing(easing) {
    if (m_target) *m_target = m_from;
  }

  /**
   * Update animation by deltaTime (in seconds).
   * Returns true when animation is complete.
   */
  bool update(float dt) {
    m_elapsed += dt * 1000.0f;
    if (m_elapsed >= m_durationMs) {
      if (m_target) *m_target = m_to;
      return true;
    }

    float t = m_elapsed / static_cast<float>(m_durationMs);
    float easedT = applyEasing(t);
    if (m_target) *m_target = m_from + (m_to - m_from) * easedT;
    return false;
  }

  bool isComplete() const { return m_elapsed >= m_durationMs; }

 private:
  float applyEasing(float t) {
    switch (m_easing) {
      case EasingType::EaseIn:
        return t * t;
      case EasingType::EaseOut:
        return 1.0f - (1.0f - t) * (1.0f - t);
      case EasingType::EaseInOut:
        return t < 0.5f ? 2.0f * t * t : 1.0f - std::pow(-2.0f * t + 2.0f, 2) / 2.0f;
      case EasingType::Linear:
      default:
        return t;
    }
  }

  float* m_target = nullptr;
  float m_from = 0.0f;
  float m_to = 0.0f;
  int m_durationMs = 200;
  float m_elapsed = 0.0f;
  EasingType m_easing = EasingType::EaseOut;
};

/**
 * Animation manager - Meyer's singleton.
 * Manages all active animations and ticks them.
 */
class Animator {
 public:
  static Animator& get() {
    static Animator instance;
    return instance;
  }

  Animator(const Animator&) = delete;
  Animator& operator=(const Animator&) = delete;
  Animator(Animator&&) = delete;
  Animator& operator=(Animator&&) = delete;

  /**
   * Add a new animation. Takes ownership.
   */
  void add(std::unique_ptr<Animation> anim) {
    m_animations.push_back(std::move(anim));
  }

  /**
   * Convenience method to animate a float value.
   */
  void animate(float* target, float from, float to,
               int durationMs = 200, EasingType easing = EasingType::EaseOut) {
    add(std::make_unique<Animation>(target, from, to, durationMs, easing));
  }

  /**
   * Update all animations. Call once per frame with delta time in seconds.
   */
  void tick(float dt) {
    m_animations.erase(
      std::remove_if(m_animations.begin(), m_animations.end(),
        [dt](std::unique_ptr<Animation>& anim) {
          return anim->update(dt);
        }),
      m_animations.end());
  }

  /**
   * Check if any animations are active.
   */
  bool hasActiveAnimations() const { return !m_animations.empty(); }

  /**
   * Clear all animations.
   */
  void clear() { m_animations.clear(); }

 private:
  Animator() = default;
  std::vector<std::unique_ptr<Animation>> m_animations;
};
