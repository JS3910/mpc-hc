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

TEST(View, ShowsTheLeftEyeOfASideBySideFrame)
{
    const VR::Part part = VR::View().FramePart();
    EXPECT_EQ(part.left, 0);
    EXPECT_EQ(part.top, 0);
    EXPECT_EQ(part.right, 0.5f);
    EXPECT_EQ(part.bottom, 1);
}
