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

TEST(View, StartsStraightAheadWithAFoVOf75Degrees)
{
    const VR::View view;
    EXPECT_EQ(view.Yaw(), 0);
    EXPECT_EQ(view.Pitch(), 0);
    EXPECT_EQ(view.FoV(), 75);
}

TEST(View, HoldsTheDirectionAndFoVItIsGiven)
{
    VR::View view;
    view.TurnTo(-40, 25);
    EXPECT_EQ(view.Yaw(), -40);
    EXPECT_EQ(view.Pitch(), 25);
    EXPECT_EQ(view.FoV(), 75);

    view.SetFoV(30);
    EXPECT_EQ(view.Yaw(), -40);
    EXPECT_EQ(view.Pitch(), 25);
    EXPECT_EQ(view.FoV(), 30);
}

TEST(View, StopsAtTheTurningLimit)
{
    VR::View view;
    view.TurnTo(91, -30);
    EXPECT_EQ(view.Yaw(), 90);
    EXPECT_EQ(view.Pitch(), -30);
    view.TurnTo(-500, 90.5);
    EXPECT_EQ(view.Yaw(), -90);
    EXPECT_EQ(view.Pitch(), 90);
    view.TurnTo(60, -91);
    EXPECT_EQ(view.Yaw(), 60);
    EXPECT_EQ(view.Pitch(), -90);
}

TEST(View, TheTurningLimitIsTheSameAtEveryFoV)
{
    VR::View view;
    view.TurnTo(90, -90);
    for (const double fov : { 30, 130, 75 }) {
        view.SetFoV(fov);
        EXPECT_EQ(view.Yaw(), 90) << "FoV " << fov;
        EXPECT_EQ(view.Pitch(), -90) << "FoV " << fov;
        view.TurnTo(100, -100);
        EXPECT_EQ(view.Yaw(), 90) << "FoV " << fov;
        EXPECT_EQ(view.Pitch(), -90) << "FoV " << fov;
    }
}

TEST(View, ShowsTheLeftEyeOfASideBySideFrame)
{
    const VR::Part part = VR::View().FramePart();
    EXPECT_EQ(part.left, 0);
    EXPECT_EQ(part.top, 0);
    EXPECT_EQ(part.right, 0.5f);
    EXPECT_EQ(part.bottom, 1);
}

TEST(View, AnEyesPictureIsSquareIn180Degrees)
{
    EXPECT_EQ(VR::View().EyeAspect(), 1);
}

TEST(PlaceFrame, ThePartFillsTheWindowAndTheRestLiesBeyondIt)
{
    const struct {
        const char* name;
        VR::Part part;
        VR::Rect frame;
    } rows[] = {
        { "left half", { 0, 0, 0.5f, 1 }, { 0, 0, 1154, 321 } },
        { "right half", { 0.5f, 0, 1, 1 }, { -577, 0, 577, 321 } },
        { "top half", { 0, 0, 1, 0.5f }, { 0, 0, 577, 642 } },
        { "bottom half", { 0, 0.5f, 1, 1 }, { 0, -321, 577, 321 } },
        { "whole frame", { 0, 0, 1, 1 }, { 0, 0, 577, 321 } },
    };
    for (const auto& row : rows) {
        const VR::Rect frame = VR::PlaceFrame(row.part, 577, 321);
        EXPECT_EQ(frame.left, row.frame.left) << row.name;
        EXPECT_EQ(frame.top, row.frame.top) << row.name;
        EXPECT_EQ(frame.right, row.frame.right) << row.name;
        EXPECT_EQ(frame.bottom, row.frame.bottom) << row.name;
    }
}

TEST(PlaceFrame, AnEdgeBetweenTwoPixelsGoesToTheNearest)
{
    // 166.67 wide from -33.33 on, 333.33 high from -66.67 on
    const VR::Rect frame = VR::PlaceFrame({ 0.2f, 0.2f, 0.8f, 0.5f }, 100, 100);
    EXPECT_EQ(frame.left, -33);
    EXPECT_EQ(frame.top, -67);
    EXPECT_EQ(frame.right, 133);
    EXPECT_EQ(frame.bottom, 267);
}
