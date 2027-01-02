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
#include "VRController.h"
#include "MainFrm.h"
#include "Monitors.h"
#include "mplayerc.h"
#include <chrono>

BEGIN_MESSAGE_MAP(CVRController, CCmdTarget)
    ON_COMMAND(ID_VRVIEW_TOGGLE, OnToggle)
    ON_UPDATE_COMMAND_UI(ID_VRVIEW_TOGGLE, OnUpdateToggle)
    // commands of CVideoGeometry, which is asked after us
    ON_UPDATE_COMMAND_UI_RANGE(ID_VIEW_VF_HALF, ID_VIEW_VF_ZOOM2, OnUpdateGeometry)
    ON_UPDATE_COMMAND_UI(ID_VIEW_VF_SWITCHZOOM, OnUpdateGeometry)
    ON_UPDATE_COMMAND_UI(ID_VIEW_VF_COMPMONDESKARDIFF, OnUpdateGeometry)
    ON_UPDATE_COMMAND_UI_RANGE(ID_VIEW_RESET, ID_PANSCAN_CENTER, OnUpdateGeometry)
    ON_UPDATE_COMMAND_UI_RANGE(ID_PANNSCAN_PRESETS_START, ID_PANNSCAN_PRESETS_END, OnUpdateGeometry)
    ON_UPDATE_COMMAND_UI_RANGE(ID_PANSCAN_ROTATEXP, ID_PANSCAN_ROTATEZM, OnUpdateGeometry)
    ON_UPDATE_COMMAND_UI(ID_PANSCAN_ROTATEZ270_OLD, OnUpdateGeometry)
    ON_UPDATE_COMMAND_UI(ID_PANSCAN_ROTATEZP2, OnUpdateGeometry)
    ON_UPDATE_COMMAND_UI_RANGE(ID_ASPECTRATIO_START, ID_ASPECTRATIO_END, OnUpdateGeometry)
    ON_UPDATE_COMMAND_UI(ID_ASPECTRATIO_NEXT, OnUpdateGeometry)
END_MESSAGE_MAP()

CVRController::CVRController(CMainFrame& frame)
    : m_frame(frame)
    , m_graph(frame.Graph())
    , m_bOn(false)
{
}

void CVRController::SwitchOn()
{
    CString name;
    name.FormatMessage(ResStr(IDS_VRVIEW_ON), ResStr(IDS_VRVIEW_180).GetString(), ResStr(IDS_VRVIEW_SIDE_BY_SIDE).GetString());

    const VR::Part part = m_view.FramePart();
    const VR::ShaderValues values = m_view.Values();
    CString error;
    const HRESULT hr = m_graph.m_pCAP3->SetResizeShader(name, VR::ShaderText(), &part.left, &values, sizeof(values), error);
    if (FAILED(hr)) {
        if (error.Trim().IsEmpty()) { // not the compiler's doing
            error.Format(_T("0x%08x"), hr);
        }
        CString text;
        text.FormatMessage(ResStr(IDS_VRVIEW_FAILED), error.GetString());
        ShowMessage(text, true);
        return;
    }

    m_bOn = true;
    m_frame.MoveVideoWindow();
    m_frame.UpdatePreviewGeometry();
    ShowMessage(name, false);
}

void CVRController::SwitchOff()
{
    StopRedraw();
    m_graph.m_pCAP3->ClearResizeShader();
    m_bOn = false;
    m_frame.MoveVideoWindow();
    m_frame.UpdatePreviewGeometry();
    ShowMessage(ResStr(IDS_VRVIEW_OFF), false);
}

// A problem is also seen when messages on the picture are off and the status bar is hidden. On and
// off are not: the bar would change the size of the picture for as long as it is there.
void CVRController::ShowMessage(LPCWSTR text, bool bProblem)
{
    m_frame.m_OSD.DisplayMessage(OSD_TOPLEFT, text, 3000);
    m_frame.SendStatusMessage(text, 3000, bProblem && !AfxGetAppSettings().fShowOSD);
}

void CVRController::Drag(int dx, int dy)
{
    if (m_view.Drag(dx, dy, m_frame.m_pVideoWnd->GetVideoRect().Height())) {
        RequestRedraw();
    }
}

// Draws what has changed in m_view, now or soon: see VR::DrawPace. Only then the renderer hears of
// it, because giving it new values can take as long as a frame that is being drawn.
void CVRController::RequestRedraw(bool bByTimer/* = false*/)
{
    CString monitor;
    CMonitors::GetNearestMonitor(m_frame.m_pVideoWnd).GetName(monitor);
    DisplayMode mode;
    const double refresh = 1.0 / (CMainFrame::GetCurDispMode(monitor, mode) && mode.freq > 1 ? mode.freq : 60);
    const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    const bool bOthersWait = HIWORD(GetQueueStatus(QS_PAINT | QS_TIMER)) != 0;

    const auto next = bByTimer ? m_pace.TimerFired(now, refresh) : m_pace.Changed(now, refresh, bOthersWait);
    if (next == VR::DrawPace::Next::DRAW) {
        const VR::Part part = m_view.FramePart();
        const VR::ShaderValues values = m_view.Values();
        m_graph.m_pCAP3->ChangeResizeShader(nullptr, &part.left, &values, sizeof(values));
        m_frame.RepaintVideo(true);
    } else if (next == VR::DrawPace::Next::START_TIMER) {
        m_frame.m_timerOneTime.Subscribe(CMainFrame::TimerOneTimeSubscriber::VR_REDRAW, [this] { RequestRedraw(true); }, 10);
    }
}

void CVRController::StopRedraw()
{
    m_frame.m_timerOneTime.Unsubscribe(CMainFrame::TimerOneTimeSubscriber::VR_REDRAW);
    m_pace.TimerStopped();
}

void CVRController::OnFileClosed()
{
    // nothing to clear in the renderer, which is gone by now
    StopRedraw();
    m_bOn = false;
    m_view = {};
}

CRect CVRController::PlaceFrame(CSize window) const
{
    const VR::Rect rect = VR::PlaceFrame(m_view.FramePart(), window.cx, window.cy);
    return CRect(rect.left, rect.top, rect.right, rect.bottom);
}

void CVRController::OnToggle()
{
    if (m_bOn) {
        SwitchOff();
    } else if (m_frame.GetPlaybackMode() != PM_FILE) {
        ShowMessage(ResStr(IDS_VRVIEW_FILES_ONLY), true);
    } else if (!m_graph.m_pCAP3 || !m_graph.m_pCAP3->CanSetResizeShader()) {
        ShowMessage(ResStr(IDS_VRVIEW_NEEDS_RENDERER), true);
    } else {
        SwitchOn();
    }
}

void CVRController::OnUpdateToggle(CCmdUI* pCmdUI)
{
    // also where VR view isn't possible, because then it has to say why
    pCmdUI->Enable(m_frame.GetLoadState() == MLS::LOADED && !m_frame.IsAudioOnly());
    pCmdUI->SetCheck(m_bOn);
}

void CVRController::OnUpdateGeometry(CCmdUI* pCmdUI)
{
    // The flattened picture always fills the window, so what these change would only be seen
    // after switching off. A command that is disabled here isn't carried out either.
    if (m_bOn) {
        pCmdUI->Enable(FALSE);
    } else {
        pCmdUI->ContinueRouting();
    }
}
