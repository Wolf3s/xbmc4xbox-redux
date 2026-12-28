/*
 *  Copyright (C) 2005-2026 Team Xodi
 *  This file is part of Xodi - https://xodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "RenderSystemXbox360.h"

#include "ServiceBroker.h"
#include "Util.h"
#include "XB360VideoConfig.h"
#include "utils/log.h"
#include "windowing/WinSystem.h"

CRenderSystemXbox360::CRenderSystemXbox360() : CRenderSystemBase()
{
  ZeroMemory(&m_d3dpp, sizeof(m_d3dpp));
  XVIDEO_MODE VideoMode;
  XGetVideoMode( &VideoMode );
  m_d3dpp.BackBufferWidth = std::min( VideoMode.dwDisplayWidth, 1280 );
  m_d3dpp.BackBufferHeight = std::min( VideoMode.dwDisplayHeight, 720 );
  m_d3dpp.BackBufferFormat = D3DFMT_LIN_X8R8G8B8;
  m_d3dpp.BackBufferCount = 1;
  m_d3dpp.EnableAutoDepthStencil = FALSE;
  m_d3dpp.AutoDepthStencilFormat = D3DFMT_D24S8;
  m_d3dpp.SwapEffect = D3DSWAPEFFECT_DISCARD;
  m_d3dpp.PresentationInterval   = D3DPRESENT_INTERVAL_DEFAULT;

  m_pD3D = NULL;
  m_pd3dDevice = NULL;
  m_pBackBuffer = NULL;
}

CRenderSystemXbox360::~CRenderSystemXbox360() {}

bool CRenderSystemXbox360::InitRenderSystem()
{
  // Create the Direct3D object
  if ((m_pD3D = Direct3DCreate9(D3D_SDK_VERSION)) == NULL)
  {
    CLog::Log(LOGFATAL, "%s: Unable to create Direct3D!", __FUNCTION__);
    return false;
  }

  // List available video modes
  g_videoConfig.GetModes(m_pD3D);

  // Init the present parameters with values that are supported
  RESOLUTION initialResolution = g_videoConfig.GetInitialMode(m_pD3D, &m_d3dpp);

  // TODO: CGraphicsContext refactor (next two lines)
  CServiceBroker::GetWinSystem()->GetGfxContext().SetD3DParameters(&m_d3dpp);
  CServiceBroker::GetWinSystem()->GetGfxContext().SetVideoResolution(initialResolution, TRUE);

  #define D3DCREATE_MULTITHREADED 0

  if (FAILED(m_pD3D->CreateDevice(0, D3DDEVTYPE_HAL, NULL, D3DCREATE_MULTITHREADED | D3DCREATE_HARDWARE_VERTEXPROCESSING, &m_d3dpp, &m_pd3dDevice)))
  {
     CLog::Log(LOGFATAL, "%s: Could not create D3D device!", __FUNCTION__);
     CLog::Log(LOGFATAL, " width/height:(%ix%i)" , m_d3dpp.BackBufferWidth, m_d3dpp.BackBufferHeight);
     CLog::Log(LOGFATAL, " refreshrate:%i" , m_d3dpp.FullScreen_RefreshRateInHz);

     if (m_d3dpp.Flags & D3DPRESENTFLAG_STEREOSCOPIC_720P_60HZ)
        CLog::Log(LOGFATAL, " 720p60hz, 16:9 widescreen");
     else
       CLog::Log(LOGFATAL, " 4:3");

        return false;
  }

  // TODO: CGraphicsContext refactor (next two lines)
  CServiceBroker::GetWinSystem()->GetGfxContext().SetD3DDevice(m_pd3dDevice);
  CServiceBroker::GetWinSystem()->GetGfxContext().CaptureStateBlock();

  m_pd3dDevice->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
  m_pd3dDevice->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
  CUtil::InitGamma();

  m_bRenderCreated = true;
  return true;
}

bool CRenderSystemXbox360::DestroyRenderSystem()
{
  m_bRenderCreated = false;

  return false;
}

bool CRenderSystemXbox360::BeginRender()
{
  if (!m_bRenderCreated)
    return false;

  m_pd3dDevice->BeginScene();

  return true;
}

bool CRenderSystemXbox360::EndRender()
{
  if (!m_bRenderCreated)
    return false;

  m_pd3dDevice->EndScene();

  return true;
}

void CRenderSystemXbox360::PresentRender(bool rendered, bool videoLayer)
{
  if (m_bRenderCreated)
    PresentRenderImpl(rendered);
}
