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

using VR::DrawPace;

// Times are seconds, and a refresh of the screen takes 0.01 unless a test says otherwise.

TEST(DrawPace, DrawsAtOnceButOncePerRefresh)
{
    DrawPace pace;
    EXPECT_EQ(pace.Changed(5, 0.01, false), DrawPace::Next::DRAW);
    EXPECT_EQ(pace.Changed(5.001, 0.01, false), DrawPace::Next::START_TIMER);
    EXPECT_EQ(pace.Changed(5.009, 0.01, false), DrawPace::Next::WAIT); // for the timer, one is enough
    EXPECT_EQ(pace.Changed(5.011, 0.01, false), DrawPace::Next::DRAW);
}

TEST(DrawPace, TheTimerDrawsWhatIsLeft)
{
    DrawPace pace;
    pace.Changed(5, 0.01, false);
    EXPECT_EQ(pace.Changed(5.001, 0.01, false), DrawPace::Next::START_TIMER);
    EXPECT_EQ(pace.TimerFired(5.008, 0.01), DrawPace::Next::START_TIMER); // too early
    EXPECT_EQ(pace.TimerFired(5.018, 0.01), DrawPace::Next::DRAW);
    EXPECT_EQ(pace.Changed(5.019, 0.01, false), DrawPace::Next::START_TIMER); // the next one

    EXPECT_EQ(pace.Changed(5.03, 0.01, false), DrawPace::Next::DRAW);
    EXPECT_EQ(pace.TimerFired(5.05, 0.01), DrawPace::Next::WAIT); // nothing is left
}

TEST(DrawPace, LetsTimersAndPaintingsGoFirst)
{
    DrawPace pace;
    EXPECT_EQ(pace.Changed(5, 0.01, true), DrawPace::Next::START_TIMER);
    EXPECT_EQ(pace.Changed(5.02, 0.01, true), DrawPace::Next::WAIT);
    EXPECT_EQ(pace.TimerFired(5.03, 0.01), DrawPace::Next::DRAW); // now it has had its turn in the queue
}

TEST(DrawPace, KeepsUpWithAThousandMovementsASecondAndDrawsTheLast)
{
    for (const int refreshes : { 60, 240 }) { // a second
        const double refresh = 1.0 / refreshes;
        // the last movement comes at any time between two drawings
        for (int movements = 1000; movements < 1020; movements++) {
            SCOPED_TRACE(testing::Message() << refreshes << " Hz, " << movements << " movements");
            DrawPace pace;
            int ms = 0, last = -100; // now, and when it was drawn last
            int timer = 0; // when it fires
            int position = 0, drawn = 0, drawings = 0;
            const auto act = [&](DrawPace::Next next) {
                if (next == DrawPace::Next::DRAW) {
                    EXPECT_GE(ms - last, 1000 * refresh);
                    last = ms;
                    drawn = position;
                    drawings++;
                } else if (next == DrawPace::Next::START_TIMER) {
                    EXPECT_EQ(timer, 0) << "is running already";
                    timer = ms + 15;
                }
            };

            while (ms++ < movements + 50) {
                if (position < movements) {
                    position++;
                    act(pace.Changed(ms / 1000.0, refresh, ms % 40 == 0)); // now and then other work waits
                }
                if (ms == timer) {
                    timer = 0;
                    act(pace.TimerFired(ms / 1000.0, refresh));
                }
            }
            EXPECT_EQ(drawn, movements);
            EXPECT_GT(drawings, 0.8 * refreshes);
        }
    }
}

TEST(DrawPace, WorksForTheNextFileWhenOneWasClosedWhileTheTimerRan)
{
    DrawPace pace;
    pace.Changed(5, 0.01, false);
    EXPECT_EQ(pace.Changed(5.001, 0.01, false), DrawPace::Next::START_TIMER);
    pace.TimerStopped();
    EXPECT_EQ(pace.Changed(5.002, 0.01, false), DrawPace::Next::START_TIMER); // and doesn't wait for the one that is gone
    EXPECT_EQ(pace.TimerFired(5.012, 0.01), DrawPace::Next::DRAW);
}
