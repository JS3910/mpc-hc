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
#include "mpc-hc/VRCore.h"

// From the left button to the direction. Positions are pixels to the right and down.

TEST(Press, IsAClickWithinTheDragDistance)
{
    VR::Press press(100, 200, 4, 6);
    int dx, dy;
    EXPECT_FALSE(press.Move(104, 206, dx, dy));
    EXPECT_FALSE(press.Move(96, 194, dx, dy));
    EXPECT_FALSE(press.IsDrag());
}

TEST(Press, CountsFromWhereItBecomesADrag)
{
    // the nearest point where it would still be a click, so that the picture starts without a jump
    const struct {
        int x, y;
        int dx, dy;
    } firsts[] = { { 105, 200, 1, 0 }, { 95, 200, -1, 0 }, { 100, 207, 0, 1 }, { 103, 193, 0, -1 }, { 150, 120, 46, -74 } };
    for (const auto& first : firsts) {
        SCOPED_TRACE(testing::Message() << "to " << first.x << ", " << first.y);
        VR::Press press(100, 200, 4, 6);
        int dx = 0, dy = 0;
        EXPECT_TRUE(press.Move(first.x, first.y, dx, dy));
        EXPECT_TRUE(press.IsDrag());
        EXPECT_EQ(dx, first.dx);
        EXPECT_EQ(dy, first.dy);
    }
}

TEST(Press, StaysADragAndGivesTheDistanceSinceTheLastTime)
{
    VR::Press press(100, 200, 4, 6);
    int dx = 0, dy = 0;
    press.Move(120, 200, dx, dy);
    EXPECT_TRUE(press.Move(125, 190, dx, dy));
    EXPECT_EQ(dx, 5);
    EXPECT_EQ(dy, -10);
    EXPECT_TRUE(press.Move(100, 200, dx, dy)); // back where it began
    EXPECT_EQ(dx, -25);
    EXPECT_EQ(dy, 10);
    EXPECT_TRUE(press.Move(101, 200, dx, dy));
    EXPECT_EQ(dx, 1);
    EXPECT_EQ(dy, 0);
    EXPECT_TRUE(press.IsDrag());
}

TEST(Drag, TurnsAgainstTheHandBy2Point4TimesTheFoVPerHeight)
{
    const struct {
        double fov, height; // of the window
        double dx, dy;
        double yaw, pitch;
    } drags[] = {
        { 75, 1080, 108, 0, -18, 0 }, // a tenth of the height, and a whole one is 180 degrees
        { 75, 1080, -108, 0, 18, 0 },
        { 75, 1080, 0, 108, 0, 18 },
        { 75, 360, 0, -36, 0, -18 },
        { 30, 720, -100, 0, 10, 0 }, // 72 degrees a height
        { 130, 2160, 0, -90, 0, -13 }, // 312
        { 50, 600, 50, -25, -10, -5 }, // 120
    };
    for (const auto& drag : drags) {
        SCOPED_TRACE(testing::Message() << drag.dx << ", " << drag.dy << " in a height of " << drag.height << " at a FoV of " << drag.fov);
        VR::View view;
        view.SetFoV(drag.fov);
        EXPECT_TRUE(view.Drag(drag.dx, drag.dy, drag.height));
        EXPECT_NEAR(view.Yaw(), drag.yaw, 1e-9);
        EXPECT_NEAR(view.Pitch(), drag.pitch, 1e-9);
        EXPECT_EQ(view.FoV(), drag.fov);
    }
}

TEST(Drag, DoesNothingWithoutAPicture)
{
    VR::View view;
    view.TurnTo(20, 10);
    EXPECT_FALSE(view.Drag(50, 0, 0)); // as in a window that was minimised during the drag
    EXPECT_EQ(view.Yaw(), 20);
    EXPECT_EQ(view.Pitch(), 10);
}

TEST(Drag, StopsAtTheTurningLimitAndComesBackAtOnce)
{
    VR::View view;
    EXPECT_TRUE(view.Drag(5000, 5000, 1080)); // far more than 90 degrees
    EXPECT_EQ(view.Yaw(), -90);
    EXPECT_EQ(view.Pitch(), 90);
    EXPECT_FALSE(view.Drag(200, 200, 1080)); // nothing to draw
    EXPECT_TRUE(view.Drag(-108, 0, 1080));
    EXPECT_NEAR(view.Yaw(), -72, 1e-9);
    EXPECT_TRUE(view.Drag(0, -108, 1080));
    EXPECT_NEAR(view.Pitch(), 72, 1e-9);
}
