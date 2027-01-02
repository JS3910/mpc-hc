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

#include "VRCore.h"

class CMainFrame;
struct CPlayerGraph;

// VR view: one eye of a VR video as a flat picture, drawn by a shader in the renderer's resize
// step. The maths is in VRCore.cpp and the shader in VRShader.cpp; this decides when VR view is
// on and says so, and turns the direction. Composed into CMainFrame, which routes its commands
// here from OnCmdMsg.
class CVRController : public CCmdTarget
{
    CMainFrame& m_frame;
    CPlayerGraph& m_graph;

    bool m_bOn;
    VR::View m_view;
    VR::DrawPace m_pace;

    void SwitchOn();
    void SwitchOff();
    void ShowMessage(LPCWSTR text, bool bProblem);

    void RequestRedraw(bool bByTimer = false);
    void StopRedraw();

public:
    explicit CVRController(CMainFrame& frame);

    bool IsOn() const { return m_bOn; }

    void Drag(int dx, int dy); // the picture, by so many pixels to the right and down

    void OnFileClosed();

    // for the seek preview
    double EyeAspect() const { return m_view.EyeAspect(); }
    CRect PlaceFrame(CSize window) const;

    afx_msg void OnToggle();
    afx_msg void OnUpdateToggle(CCmdUI* pCmdUI);
    afx_msg void OnUpdateGeometry(CCmdUI* pCmdUI);

    DECLARE_MESSAGE_MAP()
};
