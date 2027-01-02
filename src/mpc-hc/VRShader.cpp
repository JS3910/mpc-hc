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

// The only copy of the shader: the player sends this text to the renderer and the tests draw
// with it. ASCII only and no #include, because the renderer hands it to D3DCompile as it is.
// The #line makes the compiler's messages name the line in this file.
#define VR_TEXT2(x) #x
#define VR_TEXT(x) VR_TEXT2(x)

static const char shaderText[] = "#line " VR_TEXT(__LINE__) " \"VRShader.cpp\"\n" R"hlsl(
Texture2D tex : register(t0);           // one eye's part of the frame

cbuffer Slot : register(b0)             // from the renderer
{
    float4 size;                        // of the texture: width, height, 1 / width, 1 / height
    float4 area;                        // to fill, in pixels of the target: left, top, width, height
};

cbuffer Values : register(b1)           // from the player, VR::ShaderValues
{
    float3 right;                       // how the direction changes over one window height to the right
    float3 down;                        // the same downwards
    float3 ahead;                       // the direction in the middle of the window
    float2 scale;                       // picture per radian
    float2 edge;                        // where the picture ends, in radians
};

// how much a texel counts that is x away: Catmull-Rom, which enlarges sharper than linear sampling
float weight(float x)
{
    x = abs(x);
    return x < 1 ? (1.5 * x - 2.5) * x * x + 1 : x < 2 ? ((2.5 - 0.5 * x) * x - 4) * x + 2 : 0;
}

// The picture at p, in texels. The filter is stretched by the number of texels that a window pixel
// covers, its reach: then all of them count, and fine detail turns grey instead of flickering.
float3 filtered(float2 p, float2 reach)
{
    p -= 0.5;                           // now the middle of a texel is a whole number
    const float2 first = ceil(p - 2 * reach), last = p + 2 * reach;
    float3 sum = 0;
    float total = 0;                    // of the weights; stretched, they don't always add up to the same
    // real loops, because written out they take seconds to compile
    [loop] for (float y = first.y; y < last.y; y++) {
        const float row = weight((y - p.y) / reach.y);
        [loop] for (float x = first.x; x < last.x; x++) {
            const float w = row * weight((x - p.x) / reach.x);
            // Not from the outermost columns: where the renderer converts the colours with shaders,
            // the one next to the other eye's picture has some of that picture's colour in it.
            sum += w * tex.Load(int3(clamp(x, 1, size.x - 2), clamp(y, 0, size.y - 1), 0)).rgb;
            total += w;
        }
    }
    return sum / total;
}

float4 main(float4 pos : SV_Position) : SV_Target
{
    const float2 n = (pos.xy - area.xy - 0.5 * area.zw) / area.w;   // from the middle, in window heights
    const float3 d = ahead + n.x * right + n.y * down;
    const float3 dx = right / area.w, dy = down / area.w;           // its change from pixel to pixel

    // the direction as angles, sideways and up, and their change from pixel to pixel
    const float q2 = dot(d.xz, d.xz), q = sqrt(q2), l2 = q2 + d.y * d.y;
    const float2 a = float2(atan2(d.x, d.z), atan2(d.y, q));
    const float2 ax = float2((d.z * dx.x - d.x * dx.z) / q2, (q * dx.y - d.y * dot(d.xz, dx.xz) / q) / l2);
    const float2 ay = float2((d.z * dy.x - d.x * dy.z) / q2, (q * dy.y - d.y * dot(d.xz, dy.xz) / q) / l2);
    const float2 perPixel = sqrt(ax * ax + ay * ay);

    // how much of the pixel the picture covers, so that its edge has no steps
    const float2 c = saturate((edge - abs(a)) / perPixel + 0.5);
    const float cover = c.x * c.y;
    if (cover <= 0) {
        return float4(0, 0, 0, 1);
    }
    // where the picture is enlarged, the filter keeps its own size; straight up and down a pixel
    // covers any number of texels sideways, and 16 of them are enough
    const float2 reach = clamp(abs(scale) * size.xy * perPixel, 1, 16);
    return float4(cover * filtered((0.5 + scale * a) * size.xy, reach), 1);
}
)hlsl";

const char* VR::ShaderText()
{
    return shaderText;
}
