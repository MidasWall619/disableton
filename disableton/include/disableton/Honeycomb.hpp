// SPDX-License-Identifier: GPL-3.0-or-later
// Disableton: the faint honeycomb drawn behind the transport bar and the empty device chain.

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <cmath>

namespace disableton {

/// Hexagon size (centre to corner) and how strongly the lines show over the background.
inline constexpr float kHoneycombRadius = 11.0f;
inline constexpr float kHoneycombAlpha = 0.07f;

/**
 * @brief Outlines of flat-topped hexagons tiling @p area.
 *
 * The lines are drawn once into a picture at the screen's pixel density and kept until the size,
 * the colour or the density changes. Stroking hundreds of hexagons on every repaint was costly:
 * the transport repaints its clock many times a second while the song plays.
 */
class Honeycomb {
  public:
    void paint(juce::Graphics& g, juce::Rectangle<float> area, juce::Colour colour) {
        const float scale = juce::jlimit(
            1.0f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        if (area != area_ || colour != colour_ || scale != scale_ || image_.isNull())
            render(area, colour, scale);
        if (image_.isNull())
            return;
        g.saveState();
        g.reduceClipRegion(area.toNearestInt());
        g.drawImageTransformed(image_,
                               juce::AffineTransform::scale(1.0f / scale)
                                   .translated(area.getX(), area.getY()));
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
    void render(juce::Rectangle<float> area, juce::Colour colour, float scale) {
        area_ = area;
        colour_ = colour;
        scale_ = scale;
        const int w = juce::roundToInt(area.getWidth() * scale);
        const int h = juce::roundToInt(area.getHeight() * scale);
        if (w <= 0 || h <= 0) {
            image_ = {};
            return;
        }
        image_ = juce::Image(juce::Image::ARGB, w, h, true);
        juce::Graphics ig(image_);
        ig.addTransform(juce::AffineTransform::translation(-area.getX(), -area.getY())
                            .scaled(scale));
        ig.setColour(colour.withMultipliedAlpha(kHoneycombAlpha));
        ig.strokePath(build(area), juce::PathStrokeType(1.0f));
    }

    juce::Rectangle<float> area_;
    juce::Colour colour_;
    float scale_ = 0.0f;
    juce::Image image_;
};

}  // namespace disableton
