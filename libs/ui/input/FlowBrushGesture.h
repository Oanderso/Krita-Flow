/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef FLOW_BRUSH_GESTURE_H
#define FLOW_BRUSH_GESTURE_H

#include <algorithm>
#include <cmath>

// Shared calculation for the native canvas action and the standalone tests.
class FlowBrushGesture
{
public:
    enum class Axis { None, Size, Opacity };

    void begin(double size, double opacity, double maxSize)
    {
        m_axis = Axis::None;
        m_maxSize = std::max(0.01, maxSize);
        m_size = std::clamp(size, 0.01, m_maxSize);
        m_opacity = std::clamp(opacity, 0.0, 1.0);
    }

    Axis update(double dx, double dy)
    {
        if (m_axis == Axis::None && std::max(std::abs(dx), std::abs(dy)) >= 12.0) {
            // Require a dominant axis before committing to either brush property.
            if (std::abs(dx) > std::abs(dy) * 1.25) m_axis = Axis::Opacity;
            else if (std::abs(dy) > std::abs(dx) * 1.25) m_axis = Axis::Size;
        }
        return m_axis;
    }

    double size(double dy) const
    {
        return std::clamp(m_size * std::exp2(-dy * sensitivity / 120.0), 0.01, m_maxSize);
    }

    double opacity(double dx) const
    {
        return std::clamp(m_opacity + dx * sensitivity / 300.0, 0.0, 1.0);
    }

private:
    static constexpr double sensitivity = 0.65;
    Axis m_axis = Axis::None;
    double m_size = 1.0;
    double m_opacity = 1.0;
    double m_maxSize = 1000.0;
};
#endif
