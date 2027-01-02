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
        double Yaw() const { return m_yaw; }
        double Pitch() const { return m_pitch; }
        double FoV() const { return m_fov; }

        Part FramePart() const;
        ShaderValues Values() const;
    };
}
