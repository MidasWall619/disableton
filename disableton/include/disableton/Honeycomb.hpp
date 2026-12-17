// SPDX-License-Identifier: GPL-3.0-or-later
// Disableton: the faint honeycomb drawn behind the transport bar and the empty device chain.

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <cmath>

namespace disableton {

/// Hexagon size (centre to corner) and how strongly the lines show over the background.
inline constexpr float kHoneycombRadius = 11.0f;
inline constexpr float kHoneycombAlpha = 0.07f;

/** @brief Outlines of flat-topped hexagons tiling @p area, kept until its size changes. */
class Honeycomb {
  public:
    void paint(juce::Graphics& g, juce::Rectangle<float> area, juce::Colour colour) {
        if (area != area_) {
            area_ = area;
            path_ = build(area);
        }
        g.saveState();
        g.reduceClipRegion(area.toNearestInt());
        g.setColour(colour.withMultipliedAlpha(kHoneycombAlpha));
        g.strokePath(path_, juce::PathStrokeType(1.0f));
        g.restoreState();
    }

    static juce::Path build(juce::Rectangle<float> area, float r = kHoneycombRadius) {
        juce::Path path;
        const float w = 1.5f * r;
        const float h = std::sqrt(3.0f) * r;
        int column = 0;
        for (float x = area.getX() - r; x < area.getRight() + r; x += w, ++column) {
            const float offset = (column % 2) != 0 ? h * 0.5f : 0.0f;
            for (float y = area.getY() - h + offset; y < area.getBottom() + h; y += h) {
                juce::Path hex;
                hex.addPolygon({x, y}, 6, r, juce::MathConstants<float>::pi / 6.0f);
                path.addPath(hex);
            }
        }
        return path;
    }

  private:
    juce::Rectangle<float> area_;
    juce::Path path_;
};

}  // namespace disableton
