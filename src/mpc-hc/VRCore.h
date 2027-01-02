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

#pragma once

// The part of VR view that needs no window: numbers in, numbers out, without MFC, Windows or
// Direct3D. src\VRTests compiles these files by themselves.
namespace VR
{
    // Of the frame, 0 to 1.
    struct Part {
        float left, top, right, bottom;
    };

    // In pixels, from the top left corner of a window.
    struct Rect {
        int left, top, right, bottom;
    };

    // Where the whole frame has to lie so that this part of it fills a window of width x height. For
    // a renderer that can only draw whole frames: the window cuts off the rest.
    Rect PlaceFrame(const Part& part, int width, int height);

    // What the shader reads from its block "Values". The unused ones are there because HLSL doesn't
    // let a vector run over the end of a row of four floats.
    struct ShaderValues {
        float right[3], unused0;
        float down[3], unused1;
        float ahead[3], unused2;
        float scale[2], edge[2];
    };

    const char* ShaderText();

    // Which picture of the frame is shown, in which direction and how much of it. Degrees: yaw to
    // the right and pitch up from the middle, FoV from the top to the bottom of the window.
    class View
    {
        double m_yaw = 0;
        double m_pitch = 0;
        double m_fov = 75;

    public:
        void TurnTo(double yaw, double pitch);
        void SetFoV(double fov);
        // The picture follows the hand, this many pixels to the right and down in a window of this
        // height, so the direction goes left and up. True if it changed.
        bool Drag(double dx, double dy, double height);
        double Yaw() const { return m_yaw; }
        double Pitch() const { return m_pitch; }
        double FoV() const { return m_fov; }

        Part FramePart() const;
        double EyeAspect() const; // width / height that part is shown with, also if it is squeezed in the frame
        ShaderValues Values() const;
    };

    // The left button, held down in the picture: a click until the pointer has moved further than
    // Windows allows for one, and a drag from then on, also when the pointer comes back.
    class Press
    {
        int m_x, m_y; // of the press, and in a drag of the pointer
        int m_width, m_height; // how far a click may move to each side
        bool m_bDrag = false;

    public:
        Press(int x, int y, int width, int height) : m_x(x), m_y(y), m_width(width), m_height(height) {}

        // The pointer has moved. False for a click. For a drag, how far since the last call; at
        // first since the nearest point of a click, so that the picture starts without a jump.
        bool Move(int x, int y, int& dx, int& dy);
        bool IsDrag() const { return m_bDrag; }
    };

    // When to draw a change: at once, but not twice within a refresh of the screen, and not before
    // timers and paintings that wait, which would never get a turn while the mouse keeps moving.
    // What has to wait is drawn by a timer, so the last change is always seen. The caller has the
    // clock, in seconds, and the timer, and does the drawing.
    class DrawPace
    {
        double m_last = -1e9; // when the last drawing began
        bool m_bChanged = false; // since then
        bool m_bTimer = false; // is running

    public:
        enum class Next { WAIT, DRAW, START_TIMER };
        Next Changed(double now, double refresh, bool bOthersWait);
        Next TimerFired(double now, double refresh);
        void TimerStopped() { m_bTimer = false; }
    };
}
