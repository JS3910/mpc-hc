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
#include "SlotOnWarp.h"
#include "mpc-hc/VRCore.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace
{
    constexpr double rad = 3.14159265358979323846 / 180;

    struct Vector {
        double right, up, ahead;
    };

    double Length(const Vector& v)
    {
        return std::hypot(v.right, v.up, v.ahead);
    }

    double DegreesBetween(const Vector& a, const Vector& b)
    {
        if (Length(a) == 0 || Length(b) == 0) {
            return 180; // black has no direction, and must not pass for any
        }
        // not with acos, which is too coarse for small angles
        const Vector cross = { a.up * b.ahead - a.ahead * b.up, a.ahead * b.right - a.right * b.ahead, a.right * b.up - a.up * b.right };
        return atan2(Length(cross), a.right * b.right + a.up * b.up + a.ahead * b.ahead) / rad;
    }

    Vector Direction(double yaw, double pitch)
    {
        return { sin(yaw * rad) * cos(pitch * rad), sin(pitch * rad), cos(yaw * rad) * cos(pitch * rad) };
    }

    constexpr int eyeSize = 1024;

    // A frame in 180 degrees side by side with a direction in every pixel: red, green and blue
    // are how far it goes to the right, up and ahead. That vector is 1 long in the left eye's
    // picture and 2 long in the right eye's. Black is 0 long.
    Picture PaintSideBySide180()
    {
        Picture frame(eyeSize * 2, eyeSize);
        for (int y = 0; y < eyeSize; y++) {
            for (int x = 0; x < eyeSize; x++) {
                const Vector v = Direction(((x + 0.5) / eyeSize - 0.5) * 180, (0.5 - (y + 0.5) / eyeSize) * 180);
                frame.At(x, y) = { float(v.right), float(v.up), float(v.ahead), 1 };
                frame.At(eyeSize + x, y) = { float(2 * v.right), float(2 * v.up), float(2 * v.ahead), 1 };
            }
        }
        return frame;
    }

    // That frame as VR view shows it in a window.
    Picture Show(const VR::View& view, int width, int height)
    {
        static SlotOnWarp slot;
        static const Picture frame = PaintSideBySide180();
        slot.SetShader(VR::ShaderText());
        const VR::Part part = view.FramePart();
        const VR::ShaderValues values = view.Values();
        return slot.Draw(frame, &part.left, &values, sizeof(values), width, height);
    }
}

TEST(Shader, CompilesWithoutMessages)
{
    EXPECT_EQ(SlotOnWarp().SetShader(VR::ShaderText()), "");
}

TEST(Shader, ReadsItsValuesWhereTheCorePutsThem)
{
    SlotOnWarp slot;
    slot.SetShader(VR::ShaderText());
    EXPECT_EQ(slot.Offset("Values", "right"), offsetof(VR::ShaderValues, right));
    EXPECT_EQ(slot.Offset("Values", "down"), offsetof(VR::ShaderValues, down));
    EXPECT_EQ(slot.Offset("Values", "ahead"), offsetof(VR::ShaderValues, ahead));
    EXPECT_EQ(slot.Offset("Values", "scale"), offsetof(VR::ShaderValues, scale));
    EXPECT_EQ(slot.Offset("Values", "edge"), offsetof(VR::ShaderValues, edge));
}

TEST(Picture, AgreesWithWorkedExamples)
{
    // Pixels of a window of 1920x1080 and the direction in the middle of each, from another
    // program that uses the formulas of the inverse gnomonic projection, with angles instead
    // of vectors.
    const struct {
        double yaw, pitch, fov;
        struct {
            int x, y;
            double yaw, pitch;
        } pixels[3];
    } examples[] = {
        { 0, 0, 130, { { 0, 0, -75.29519, 28.53981 }, { 960, 540, 0.11377, -0.11377 }, { 480, 810, -62.29410, -26.53981 } } },
        { 10, 5, 30, { { 0, 0, -16.07650, 18.09146 }, { 960, 540, 10.01427, 4.98578 }, { 1919, 1079, 35.03198, -9.06506 } } },
        { 30, 20, 75, { { 0, 0, -33.57696, 34.90787 }, { 960, 540, 30.04331, 19.95929 }, { 1919, 540, 85.41792, 11.64713 } } },
        { -60, -45, 75, { { 960, 0, -59.96741, -7.52563 }, { 960, 540, -59.94239, -45.04069 }, { 1919, 1079, 23.09858, -42.28880 } } },
    };
    for (const auto& example : examples) {
        VR::View view;
        view.TurnTo(example.yaw, example.pitch);
        view.SetFoV(example.fov);
        const Picture shown = Show(view, 1920, 1080);
        for (const auto& pixel : example.pixels) {
            const Pixel& p = shown.At(pixel.x, pixel.y);
            EXPECT_LT(DegreesBetween({ p.r, p.g, p.b }, Direction(pixel.yaw, pixel.pitch)), 0.01)
                    << "pixel " << pixel.x << ", " << pixel.y << " at yaw " << example.yaw << ", pitch " << example.pitch << ", FoV " << example.fov;
        }
    }
}

TEST(Picture, EveryPixelShowsItsDirectionInTheLeftEyeOrBlack)
{
    const struct {
        double yaw, pitch, fov;
    } views[] = { { 0, 0, 75 }, { -40, 0, 30 }, { 25, 60, 130 }, { -60, 20, 75 }, { 90, 0, 75 }, { 90, 0, 30 }, { 0, -90, 75 } };
    const struct {
        int width, height;
    } windows[] = { { 640, 360 }, { 360, 360 }, { 241, 361 } };

    for (const auto& [yaw, pitch, fov] : views) {
        VR::View view;
        view.TurnTo(yaw, pitch);
        view.SetFoV(fov);
        for (const auto& [width, height] : windows) {
            SCOPED_TRACE(testing::Message() << "yaw " << yaw << ", pitch " << pitch << ", FoV " << fov << ", window " << width << "x" << height);
            const Picture shown = Show(view, width, height);
            const double perPixel = tan(fov / 2 * rad) * 2 / height;
            const double sinYaw = sin(yaw * rad), cosYaw = cos(yaw * rad), sinPitch = sin(pitch * rad), cosPitch = cos(pitch * rad);
            // how fast a direction comes forward from one pixel to the next
            const double aheadPerPixel = std::max(std::hypot(sinYaw, cosYaw * sinPitch) * perPixel, 1e-9);

            for (int y = 0; y < height; y++) {
                for (int x = 0; x < width; x++) {
                    // from straight ahead, first up or down and then sideways
                    const double right = (x + 0.5 - width / 2.0) * perPixel, up = (height / 2.0 - y - 0.5) * perPixel;
                    const double ahead = cosPitch - up * sinPitch;
                    const Vector expected = { right * cosYaw + ahead * sinYaw, up * cosPitch + sinPitch, ahead * cosYaw - right * sinYaw };
                    // The picture ends where a direction goes neither ahead nor back. That line is
                    // drawn smoothly: a pixel is as bright as the share of it that is in front.
                    const double share = std::clamp(expected.ahead / aheadPerPixel + 0.5, 0.0, 1.0);

                    const Pixel& p = shown.At(x, y);
                    const Vector seen = { p.r, p.g, p.b };
                    // straight up and down the left and right edges meet, and the share is only roughly right
                    const bool atPole = std::hypot(expected.right, expected.ahead) < 3 * perPixel;
                    ASSERT_NEAR(Length(seen), share, atPole ? 0.05 : 0.01) << "pixel " << x << ", " << y;
                    if (expected.ahead > 0) {
                        // At the edge the picture shows its last column but one, the middle of which
                        // is one and a half texels away. The filter notices that from two and a half
                        // texels before the edge on, or as many window pixels where those are larger.
                        const double texel = 180.0 / eyeSize, pixel = perPixel / Length(expected) / rad;
                        const double fromEdge = asin(expected.ahead / Length(expected)) / rad;
                        const bool atEdge = fromEdge < 2.5 * std::max(texel, pixel);
                        ASSERT_LT(DegreesBetween(seen, expected), atEdge ? 1.5 * texel + 0.01 : 0.01) << "pixel " << x << ", " << y;
                    }
                    ASSERT_EQ(p.a, 1) << "pixel " << x << ", " << y;
                }
            }
        }
    }
}

TEST(Picture, EndsInTheMiddleOfTheWindowAtTheTurningLimit)
{
    const struct {
        const char* name;
        double dx, dy; // a drag that goes on for long after the limit
        bool (*inPicture)(double right, double down); // from the middle of the window
    } limits[] = {
        { "left", 1e6, 0, [](double right, double) { return right > 0; } },
        { "right", -1e6, 0, [](double right, double) { return right < 0; } },
        { "straight up", 0, 1e6, [](double, double down) { return down > 0; } },
        { "straight down", 0, -1e6, [](double, double down) { return down < 0; } },
    };
    const struct {
        int width, height;
    } windows[] = { { 640, 360 }, { 360, 360 }, { 240, 360 } };

    for (const auto& limit : limits) {
        for (const double fov : { 30, 75, 130 }) {
            VR::View view;
            view.SetFoV(fov);
            view.Drag(limit.dx, limit.dy, 360);
            for (const auto& [width, height] : windows) {
                const Picture shown = Show(view, width, height);
                for (int y = 0; y < height; y++) {
                    for (int x = 0; x < width; x++) {
                        const Pixel& p = shown.At(x, y);
                        ASSERT_NEAR(Length({ p.r, p.g, p.b }), limit.inPicture(x + 0.5 - width / 2, y + 0.5 - height / 2) ? 1 : 0, 0.05)
                                << limit.name << ", FoV " << fov << ", window " << width << "x" << height << ", pixel " << x << ", " << y;
                    }
                }
            }
        }
    }
}
