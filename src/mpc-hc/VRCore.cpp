/*
 * (C) 2027 see Authors.txt
 *
 * This file is part of MPC-HC.
 *
 * MPC-HC is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * MPC-HC is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include "stdafx.h"
#include "VRCore.h"
#include <algorithm>
#include <cmath>

namespace VR
{
    static constexpr double PI = 3.14159265358979323846;
    static constexpr double RAD = PI / 180;

    Rect PlaceFrame(const Part& part, int width, int height)
    {
        const double frameWidth = width / (double(part.right) - part.left);
        const double frameHeight = height / (double(part.bottom) - part.top);
        const double left = -part.left * frameWidth, top = -part.top * frameHeight;
        return { int(lround(left)), int(lround(top)), int(lround(left + frameWidth)), int(lround(top + frameHeight)) };
    }

    void View::TurnTo(double yaw, double pitch)
    {
        // the turning limit: the edge of the picture in the middle of the window, and straight up and down
        m_yaw = std::clamp(yaw, -90.0, 90.0);
        m_pitch = std::clamp(pitch, -90.0, 90.0);
    }

    void View::SetFoV(double fov)
    {
        m_fov = fov;
    }

    bool View::Drag(double dx, double dy, double height)
    {
        if (height <= 0) {
            return false; // no picture to drag, in a minimized window for example
        }
        const double yaw = m_yaw, pitch = m_pitch;
        const double perPixel = m_fov * 2.4 / height;
        TurnTo(yaw - dx * perPixel, pitch + dy * perPixel);
        return m_yaw != yaw || m_pitch != pitch;
    }

    Part View::FramePart() const
    {
        return { 0, 0, 0.5f, 1 };
    }

    double View::EyeAspect() const
    {
        return 1; // 180 degrees both ways
    }

    ShaderValues View::Values() const
    {
        // the window stands at a distance of 1, upright on the direction
        const double sinYaw = sin(m_yaw * RAD), cosYaw = cos(m_yaw * RAD);
        const double sinPitch = sin(m_pitch * RAD), cosPitch = cos(m_pitch * RAD);
        const double height = 2 * tan(m_fov * RAD / 2);

        ShaderValues v = {};
        v.right[0] = float(height * cosYaw);
        v.right[2] = float(-height * sinYaw);
        v.down[0] = float(height * sinYaw * sinPitch);
        v.down[1] = float(-height * cosPitch);
        v.down[2] = float(height * cosYaw * sinPitch);
        v.ahead[0] = float(sinYaw * cosPitch);
        v.ahead[1] = float(sinPitch);
        v.ahead[2] = float(cosYaw * cosPitch);
        v.scale[0] = float(1 / PI);
        v.scale[1] = float(-1 / PI);
        v.edge[0] = float(PI / 2);
        v.edge[1] = 1e9f; // no edge: the picture reaches straight up and straight down
        return v;
    }

    bool Press::Move(int x, int y, int& dx, int& dy)
    {
        if (!m_bDrag) {
            const int nearestX = std::clamp(x, m_x - m_width, m_x + m_width);
            const int nearestY = std::clamp(y, m_y - m_height, m_y + m_height);
            if (x == nearestX && y == nearestY) {
                return false;
            }
            m_bDrag = true;
            m_x = nearestX;
            m_y = nearestY;
        }
        dx = x - m_x;
        dy = y - m_y;
        m_x = x;
        m_y = y;
        return true;
    }

    DrawPace::Next DrawPace::Changed(double now, double refresh, bool bOthersWait)
    {
        if (!bOthersWait && now - m_last >= refresh) {
            m_last = now;
            m_bChanged = false;
            return Next::DRAW;
        }
        m_bChanged = true;
        if (m_bTimer) {
            return Next::WAIT;
        }
        m_bTimer = true;
        return Next::START_TIMER;
    }

    DrawPace::Next DrawPace::TimerFired(double now, double refresh)
    {
        m_bTimer = false;
        return m_bChanged ? Changed(now, refresh, false) : Next::WAIT;
    }
}
