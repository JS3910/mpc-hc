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
#include <functional>

// How VR view reads the frame: sharp where it is enlarged, calm where it is reduced. The frames
// hold patterns that are known everywhere, not only in the middle of each texel. So a window pixel
// can be held against what the pattern has at the very place where the pixel looks. Colours go
// from 0 to 1, and 0.01 is two to three of the 255 steps of an ordinary video.

namespace
{
    constexpr double pi = 3.14159265358979323846;

    // A quarter of an 8192x4096 frame in a quarter of a 1920x1080 window. Every window pixel then
    // covers as many texels as with the whole ones, for a sixteenth of the work.
    constexpr int eyeSize = 1024;
    constexpr int windowWidth = 480, windowHeight = 270;

    // In the left eye's picture, in texels from its left and top edge.
    struct Place {
        double x, y;
    };

    using Pattern = std::function<Pixel(const Place&)>;

    // Waves between black and full colour: sideways in red, upright in green, slanted in blue.
    Pattern Waves(double texelsLong)
    {
        return [texelsLong](const Place& place) {
            const auto wave = [texelsLong](double texels) { return float(0.5 + 0.5 * sin(texels / texelsLong * 2 * pi)); };
            return Pixel{ wave(place.x), wave(place.y), wave((place.x + place.y) / std::sqrt(2)), 1 };
        };
    }

    // A frame in 180 degrees side by side with the pattern in the left eye's picture.
    Picture Paint(const Pattern& pattern, int size = eyeSize)
    {
        Picture frame(size * 2, size);
        for (int y = 0; y < size; y++) {
            for (int x = 0; x < size; x++) {
                frame.At(x, y) = pattern({ x + 0.5, y + 0.5 });
            }
        }
        return frame;
    }

    VR::View Look(double yaw, double pitch, double fov)
    {
        VR::View view;
        view.TurnTo(yaw, pitch);
        view.SetFoV(fov);
        return view;
    }

    Picture Show(const Picture& frame, const VR::View& view, int width = windowWidth, int height = windowHeight)
    {
        static SlotOnWarp slot;
        static const std::string messages = slot.SetShader(VR::ShaderText()); // once for all pictures
        const VR::Part part = view.FramePart();
        const VR::ShaderValues values = view.Values();
        return slot.Draw(frame, &part.left, &values, sizeof(values), width, height);
    }

    // Where the middle of a window pixel looks.
    Place PlaceOf(const VR::View& view, int x, int y, int width = windowWidth, int height = windowHeight)
    {
        const double perPixel = tan(view.FoV() / 360 * pi) * 2 / height;
        const double right = (x + 0.5 - width / 2.0) * perPixel, up = (height / 2.0 - y - 0.5) * perPixel;
        const double sinPitch = sin(view.Pitch() / 180 * pi), cosPitch = cos(view.Pitch() / 180 * pi);
        const double ahead = cosPitch - up * sinPitch;
        const double yaw = view.Yaw() / 180 * pi + atan2(right, ahead);
        const double pitch = atan2(up * cosPitch + sinPitch, std::hypot(right, ahead));
        return { (0.5 + yaw / pi) * eyeSize, (0.5 - pitch / pi) * eyeSize };
    }

    // What linear sampling reads there.
    Pixel Linear(const Picture& frame, const Place& place)
    {
        const double x = place.x - 0.5, y = place.y - 0.5;
        const int left = int(x), top = int(y);
        const float right = float(x - left), down = float(y - top); // share of the next texel
        const auto mix = [](const Pixel& a, const Pixel& b, float share) {
            return Pixel{ a.r + (b.r - a.r) * share, a.g + (b.g - a.g) * share, a.b + (b.b - a.b) * share, 1 };
        };
        return mix(mix(frame.At(left, top), frame.At(left + 1, top), right), mix(frame.At(left, top + 1), frame.At(left + 1, top + 1), right), down);
    }

    // In the colour that differs the most.
    double Difference(const Pixel& a, const Pixel& b)
    {
        return std::max({ std::abs(a.r - b.r), std::abs(a.g - b.g), std::abs(a.b - b.b) });
    }
}

TEST(Sampling, EnlargedIsMuchCloserToTheTruePatternThanLinearSampling)
{
    // Half way between two texels linear sampling takes 0.15 off waves of this length, and
    // Catmull-Rom 0.06.
    const Pattern waves = Waves(4);
    const Picture frame = Paint(waves);
    const VR::View view = Look(0, 0, 30);
    const Picture shown = Show(frame, view);

    double most = 0, mostOfLinear = 0;
    for (int y = 0; y < windowHeight; y++) {
        for (int x = 0; x < windowWidth; x++) {
            const Place place = PlaceOf(view, x, y);
            most = std::max(most, Difference(shown.At(x, y), waves(place)));
            mostOfLinear = std::max(mostOfLinear, Difference(Linear(frame, place), waves(place)));
        }
    }
    EXPECT_LT(most, 0.5 * mostOfLinear);
}

TEST(Sampling, ReducedTurnsTheFinestPatternsIntoEvenGrey)
{
    // black and white texels taking turns: sideways in red, upright in green, both ways in blue
    const Picture frame = Paint([](const Place& place) {
        const int column = int(place.x) % 2, row = int(place.y) % 2;
        return Pixel{ float(column), float(row), float((column + row) % 2), 1 };
    });
    const Picture shown = Show(frame, Look(0, 0, 130));

    // Only where the frame is reduced to half or less does every window pixel cover a black and a
    // white texel. Even with this FoV that is no more than the middle third of the width and the
    // middle 59 % of the height.
    const int left = windowWidth / 3, top = int(windowHeight * 0.205);
    for (int y = top; y < windowHeight - top; y++) {
        for (int x = left; x < windowWidth - left; x++) {
            ASSERT_LT(Difference(shown.At(x, y), { 0.5f, 0.5f, 0.5f, 1 }), 0.01) << "pixel " << x << ", " << y;
        }
    }
}

TEST(Sampling, ReducedKeepsWhatTheWindowCanShow)
{
    // In the middle, where the frame is reduced the most, these waves are four window pixels long.
    // Averaged over nothing but the pixel's own area they would be off by 0.05 there.
    const Pattern waves = Waves(21);
    const VR::View view = Look(0, 0, 130);
    const Picture shown = Show(Paint(waves), view);
    for (int y = 0; y < windowHeight; y++) {
        for (int x = 0; x < windowWidth; x++) {
            ASSERT_LT(Difference(shown.At(x, y), waves(PlaceOf(view, x, y))), 0.05) << "pixel " << x << ", " << y;
        }
    }
}

TEST(Sampling, LookingUpEachWayIsReducedByItsOwnMeasure)
{
    // Straight up all that is sideways comes together. From 75 degrees up a window pixel covers
    // seven texels and more sideways, but not even two upright. So these waves are shorter than
    // a pixel sideways, and nearly four pixels long upright.
    const Pattern waves = Waves(7);
    const VR::View view = Look(0, 75, 75);
    const Picture shown = Show(Paint(waves), view, 1, 271);
    for (int y = 90; y <= 135; y++) { // from just before straight up to the middle of the window
        const Pixel& p = shown.At(0, y);
        ASSERT_NEAR(p.r, 0.5, 0.01) << "pixel " << y;
        ASSERT_NEAR(p.g, waves(PlaceOf(view, 0, y, 1, 271)).g, 0.05) << "pixel " << y;
    }
}

TEST(Sampling, NoLineWhereEnlargedGoesOverIntoReduced)
{
    // Along these two lines of window pixels the pattern doesn't change, and every pixel looks half
    // way between two texels, where one way of sampling differs the most from another. A change to
    // linear sampling would show as a step of 0.08.
    const Picture frame = Paint(Waves(3));

    // upright waves along the horizon: a little enlarged at the sides, a little reduced in the middle
    const Picture ahead = Show(frame, Look(0, 0, 50), 480, 271);
    for (int x = 1; x < 480; x++) {
        ASSERT_NEAR(ahead.At(x, 135).g, ahead.At(x - 1, 135).g, 0.01) << "pixel " << x;
    }

    // sideways waves on the way to straight down: a little enlarged at first, then reduced ever more
    const Picture down = Show(frame, Look(0, -90, 75), 1, 801);
    for (int y = 1; y < 400; y++) {
        ASSERT_NEAR(down.At(0, y).r, down.At(0, y - 1).r, 0.01) << "pixel " << y;
    }
}

TEST(Sampling, NoJumpWhileTheFoVChanges)
{
    // The middle pixel looks half way between two texels all the time. Averaged over nothing but
    // the pixel's own area, the waves there would change by up to 0.004 with every half degree.
    // Frame and window have a sixteenth of their width and height, because it takes 200 pictures.
    const Picture frame = Paint(Waves(3), 256);
    Pixel before = Show(frame, Look(0, 0, 30), 1, 67).At(0, 33);
    for (double fov = 30.5; fov <= 130; fov += 0.5) {
        const Pixel p = Show(frame, Look(0, 0, fov), 1, 67).At(0, 33);
        ASSERT_LT(Difference(p, before), 0.01) << "FoV " << fov;
        before = p;
    }
}

TEST(Sampling, AnEvenPictureStaysEven)
{
    const Picture frame = Paint([](const Place&) { return Pixel{ 1, 1, 1, 1 }; });
    const Picture shown = Show(frame, Look(0, 0, 130)); // enlarged three times at the sides, reduced five times in the middle
    for (const Pixel& p : shown.pixels) {
        ASSERT_NEAR(p.r, 1, 0.5 / 1023); // half a step of a ten-bit picture
    }
}

TEST(Sampling, TheEdgeShowsNothingOfTheOtherEyesColour)
{
    // Colour has half the resolution of brightness. Where the renderer converts it with shaders, the
    // column of one eye that lies next to the other eye's picture gets some of the colour there.
    const Picture frame = Paint([](const Place& place) {
        const bool outermost = place.x < 1 || place.x > eyeSize - 1;
        return outermost ? Pixel{ 1, 0, 0, 1 } : Pixel{ 0.5f, 0.5f, 0.5f, 1 };
    });
    for (const double yaw : { -90, 90 }) {
        for (const Pixel& p : Show(frame, Look(yaw, 0, 30)).pixels) {
            ASSERT_NEAR(p.r, p.g, 1e-6) << "yaw " << yaw;
        }
    }
}
