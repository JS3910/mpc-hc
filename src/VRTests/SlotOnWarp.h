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

#include <memory>
#include <string>
#include <vector>

struct Pixel {
    float r, g, b, a;
};

struct Picture {
    int width, height;
    std::vector<Pixel> pixels;

    Picture(int w, int h) : width(w), height(h), pixels(size_t(w) * h) {}
    Pixel& At(int x, int y) { return pixels[size_t(y) * width + x]; }
    const Pixel& At(int x, int y) const { return pixels[size_t(y) * width + x]; }
};

// Stands in for the slot of MPC Video Renderer, where a shader of the player takes the place of
// the resize step: compiles a shader and draws with it as the renderer does, but on Windows'
// software Direct3D (WARP), without a window or a graphics card. Pictures go in and come out
// as 32-bit floats, so that colours can carry exact numbers. Whatever fails throws, and
// GoogleTest shows that as a failed test.
class SlotOnWarp
{
    struct Device;
    std::unique_ptr<Device> m;

public:
    SlotOnWarp();
    ~SlotOnWarp();

    // Returns what the compiler has to say about a shader that works.
    std::string SetShader(const char* text);

    // Where a variable starts in one of the shader's constant blocks, in bytes.
    size_t Offset(const char* block, const char* variable) const;

    // Fills an area of width by height from a part of the frame: left, top, right, bottom, 0 to 1.
    Picture Draw(const Picture& frame, const float* part, const void* values, size_t valuesSize, int width, int height);
};
