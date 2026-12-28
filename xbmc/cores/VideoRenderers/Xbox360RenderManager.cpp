/*
 *      Copyright (C) 2005-2013 Team XBMC
 *      http://xbmc.org
 *
 *  This Program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2, or (at your option)
 *  any later version.
 *
 *  This Program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with XBMC; see the file COPYING.  If not, see
 *  <http://www.gnu.org/licenses/>.
 *
 */

#include "system.h"
#include "utils/log.h"
#include "Xbox360RenderManager.h"
#include "threads/SingleLock.h"

#include "PixelShaderRenderer.h"
#ifndef __XBOX_360__
#include "ComboRenderer.h"
#include "RGBRenderer.h"
#include "RGBRendererV2.h"
#endif
#include "application/Application.h"
#include "application/ApplicationComponents.h"
#include "application/ApplicationPlayer.h"
#include "messaging/ApplicationMessenger.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "settings/MediaSettings.h"

CXBox360RenderManager g_renderManager;

using namespace KODI::MESSAGING;

#define MAXPRESENTDELAY 500

/* at any point we want an exclusive lock on rendermanager */
/* we must make sure we don't have a graphiccontext lock */
/* these two functions allow us to step out from that lock */
/* and reaquire it after having the exclusive lock */

//VBlank information
HANDLE g_eventVBlank=NULL;
void VBlankCallback(D3DVBLANKDATA *pData)
{
  PulseEvent(g_eventVBlank);
}


CXBox360RenderManager::CXBox360RenderManager() : CThread("AsyncRenderer")
{
  m_pRenderer = NULL;
  m_bPauseDrawing = false;
  m_bIsStarted = false;
  m_pDevice = NULL;

  m_presentdelay = 5; //Just a guess to what delay we have
  m_presentfield = FS_NONE;
  m_presenttime = 0;
  m_rendermethod = 0;
}

CXBox360RenderManager::~CXBox360RenderManager()
{
  CSingleExit leaveIt(CServiceBroker::GetWinSystem()->GetGfxContext());
  CExclusiveLock lock(m_sharedSection);

  delete m_pRenderer;
  m_pRenderer = NULL;
}

bool CXBox360RenderManager::Configure(unsigned int width, unsigned int height, unsigned int d_width, unsigned int d_height, float fps, unsigned flags)
{
  CSingleExit leaveIt(CServiceBroker::GetWinSystem()->GetGfxContext());
  CExclusiveLock lock(m_sharedSection);

  if(!m_pRenderer)
  {
    CLog::Log(LOGERROR, "%s called without a valid Renderer object", __FUNCTION__);
    return false;
  }

  bool result = m_pRenderer->Configure(width, height, d_width, d_height, fps, flags);
  if(result)
  {
    if( flags & CONF_FLAGS_FULLSCREEN )
    {
      lock.Leave();
      CServiceBroker::GetAppMessenger()->PostMsg(TMSG_SWITCHTOFULLSCREEN);
      lock.Enter();
    }
    m_pRenderer->Update(false);
    m_bIsStarted = true;
  }

  return result;
}

bool CXBox360RenderManager::IsConfigured()
{
  if (!m_pRenderer)
    return false;
  return m_pRenderer->IsConfigured();
}

void CXBox360RenderManager::Update(bool bPauseDrawing)
{
  CSingleExit leaveIt(CServiceBroker::GetWinSystem()->GetGfxContext());
  CExclusiveLock lock(m_sharedSection);

  m_bPauseDrawing = bPauseDrawing;
  if (m_pRenderer)
  {
    m_pRenderer->Update(bPauseDrawing);
  }
}

void CXBox360RenderManager::RenderUpdate(bool clear, DWORD flags, DWORD alpha)
{
  CSingleExit leaveIt(CServiceBroker::GetWinSystem()->GetGfxContext());
  CSharedLock lock(m_sharedSection);

  if (m_pRenderer)
    m_pRenderer->RenderUpdate(clear, flags, alpha);
}

unsigned int CXBox360RenderManager::PreInit()
{
  CSingleExit leaveIt(CServiceBroker::GetWinSystem()->GetGfxContext());
  CExclusiveLock lock(m_sharedSection);

  if(!g_eventVBlank)
  {
    //Only do this on first run
    g_eventVBlank = CreateEvent(NULL,FALSE,FALSE,NULL);
    m_pDevice->SetVerticalBlankCallback((D3DVBLANKCALLBACK)VBlankCallback);
  }

  /* no pedning present */
  m_eventPresented.Set();

  m_bIsStarted = false;
  m_bPauseDrawing = false;
  m_presentdelay = 5;
#ifdef WIP
  if (!m_pRenderer)
  {
    // no renderer
    m_rendermethod = CServiceBroker::GetSettingsComponent()->GetSettings()->GetInt("videoplayer.rendermethod");
    if (m_rendermethod == RENDER_OVERLAYS)
    {
      CLog::Log(LOGDEBUG, __FUNCTION__" - Selected Overlay-Renderer");
      m_pRenderer = new CComboRenderer(CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice());
    }
    else if (m_rendermethod == RENDER_HQ_RGB_SHADER)
    {
      CLog::Log(LOGDEBUG, __FUNCTION__" - Selected RGB-Renderer");
      m_pRenderer = new CRGBRenderer(CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice());
    }
    else if (m_rendermethod == RENDER_HQ_RGB_SHADERV2)
    {
      CLog::Log(LOGDEBUG, __FUNCTION__" - Selected RGB-Renderer V2");
      m_pRenderer = new CRGBRendererV2(CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice());
    }
    else // if (CServiceBroker::GetSettingsComponent()->GetSettings()->GetInt("videoplayer.rendermethod") == RENDER_LQ_RGB_SHADER)
    {
      CLog::Log(LOGDEBUG, __FUNCTION__" - Selected LQShader-Renderer");
      m_pRenderer = new CPixelShaderRenderer(CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice());
    }
  }
#endif

  return m_pRenderer->PreInit();
}

void CXBox360RenderManager::UnInit()
{
  CSingleExit leaveIt(CServiceBroker::GetWinSystem()->GetGfxContext());

  m_bStop = true;
  m_eventFrame.Set();
  StopThread();

  CExclusiveLock lock(m_sharedSection);

  m_bIsStarted = false;
  if (m_pRenderer)
  {
    m_pRenderer->UnInit();
    delete m_pRenderer;
    m_pRenderer = NULL;
  }
}

void CXBox360RenderManager::SetupScreenshot()
{
  CSharedLock lock(m_sharedSection);
  if (m_pRenderer)
    m_pRenderer->SetupScreenshot();
}

void CXBox360RenderManager::CreateThumbnail(LPDIRECT3DSURFACE9 surface, unsigned int width, unsigned int height)
{
  CSingleExit leaveIt(CServiceBroker::GetWinSystem()->GetGfxContext());
  CExclusiveLock lock(m_sharedSection);

  if (m_pRenderer)
    m_pRenderer->CreateThumbnail(surface, width, height);
}


void CXBox360RenderManager::FlipPage(DWORD delay /* = 0LL*/, int source /*= -1*/, EFIELDSYNC sync /*= FS_NONE*/)
{
  DWORD timestamp = 0;

  if(delay > MAXPRESENTDELAY) delay = MAXPRESENTDELAY;
  if(delay > 0)
    timestamp = GetTickCount() + delay;

  CSharedLock lock(m_sharedSection);
  if(!m_pRenderer) return;

  /* make sure any previous frame was presented */
  if( !m_eventPresented.WaitMSec(MAXPRESENTDELAY*2) )
    CLog::Log(LOGERROR, " - Timeout waiting for previous frame to be presented");

  m_presenttime = timestamp;
  m_presentfield = sync;

  CSingleLock lock2(CServiceBroker::GetWinSystem()->GetGfxContext());
  const CApplicationComponents &components = CServiceBroker::GetAppComponents();
  const boost::shared_ptr<const CApplicationPlayer> appPlayer = components.GetComponent<CApplicationPlayer>();
  if( CServiceBroker::GetWinSystem()->GetGfxContext().IsFullScreenVideo() && !appPlayer->IsPaused() )
  {
    lock2.Leave();

    m_pRenderer->FlipPage(source);

    if( !IsRunning() ) CThread::Create();
    m_eventFrame.Set();
  }
  else
  {
    lock2.Leave();

    /* if we are not in fullscreen, we don't control when we render */
    /* so we must await the time and flip then */
    while( timestamp > GetTickCount() && !CThread::m_bStop) Sleep(1);
    m_pRenderer->FlipPage(source);
    m_eventPresented.Set();
  }
}

float CXBox360RenderManager::GetMaximumFPS()
{
  float fps;
  int res = CServiceBroker::GetWinSystem()->GetGfxContext().GetVideoResolution();
  EINTERLACEMETHOD method = CMediaSettings::GetInstance().GetCurrentVideoSettings().m_InterlaceMethod;

  if( res == RES_PAL_4x3 || res == RES_PAL_16x9 )
    fps = 50.0f;
  else
    fps = 60000.0f/1001.0f;

  if( m_rendermethod == RENDER_HQ_RGB_SHADER
   || m_rendermethod == RENDER_HQ_RGB_SHADERV2)
  {
    if((method == VS_INTERLACEMETHOD_AUTO && m_presentfield != FS_NONE)
    || method == VS_INTERLACEMETHOD_RENDER_BOB )
      fps *= 0.5;
  }

  return fps;
}

void CXBox360RenderManager::Present()
{
  if (!m_pRenderer)
  {
    CLog::Log(LOGERROR, "%s called without valid Renderer object", __FUNCTION__);
    return;
  }

  EINTERLACEMETHOD mInt = CMediaSettings::GetInstance().GetCurrentVideoSettings().m_InterlaceMethod;

  /* check for forced fields */
  if( mInt == VS_INTERLACEMETHOD_AUTO && m_presentfield != FS_NONE )
  {
    /* this is uggly to do on each frame, should only need be done once */
    int mResolution = CServiceBroker::GetWinSystem()->GetGfxContext().GetVideoResolution();
    if( m_rendermethod == RENDER_HQ_RGB_SHADER
     || m_rendermethod == RENDER_HQ_RGB_SHADERV2 )
      mInt = VS_INTERLACEMETHOD_RENDER_BOB;
    else if( mResolution == RES_HDTV_480p_16x9
          || mResolution == RES_HDTV_480p_4x3
          || mResolution == RES_HDTV_720p
          || mResolution == RES_HDTV_1080i )
      mInt = VS_INTERLACEMETHOD_RENDER_BLEND;
    else
      mInt = VS_INTERLACEMETHOD_RENDER_BOB;
  }
  else if( mInt == VS_INTERLACEMETHOD_RENDER_BOB_INVERTED || mInt == VS_INTERLACEMETHOD_RENDER_WEAVE_INVERTED )
  {
    /* all methods should default to odd if nothing is specified */
    if( m_presentfield == FS_EVEN )
      m_presentfield = FS_ODD;
    else
      m_presentfield = FS_EVEN;
  }

  /* if we have a field, we will have a presentation delay */
  if( m_presentfield == FS_NONE )
    m_presentdelay = 20;
  else
    m_presentdelay = 40;

  if( m_presenttime >= m_presentdelay )
    m_presenttime -=  m_presentdelay;
  else
    m_presenttime = 0;

  if( mInt == VS_INTERLACEMETHOD_RENDER_BOB || mInt == VS_INTERLACEMETHOD_RENDER_BOB_INVERTED)
    PresentBob();
  else if( mInt == VS_INTERLACEMETHOD_RENDER_WEAVE || mInt == VS_INTERLACEMETHOD_RENDER_WEAVE_INVERTED)
    PresentWeave();
  else if( mInt == VS_INTERLACEMETHOD_RENDER_BLEND )
    PresentBlend();
  else
    PresentSingle();
}

/* simple present method */
void CXBox360RenderManager::PresentSingle()
{
  CSingleLock lock(CServiceBroker::GetWinSystem()->GetGfxContext());

  m_pRenderer->RenderUpdate(true, 0, 255);

  while( m_presenttime > GetTickCount() && !CThread::m_bStop ) Sleep(1);

  m_pDevice->Present( NULL, NULL, NULL, NULL );
}

/* new simpler method of handling interlaced material, *
 * we just render the two fields right after eachother */
void CXBox360RenderManager::PresentBob()
{
  CSingleLock lock(CServiceBroker::GetWinSystem()->GetGfxContext());

  if( m_presentfield == FS_EVEN )
    m_pRenderer->RenderUpdate(true, RENDER_FLAG_EVEN | RENDER_FLAG_NOUNLOCK , 255);
  else
    m_pRenderer->RenderUpdate(true, RENDER_FLAG_ODD | RENDER_FLAG_NOUNLOCK, 255);

  if( m_presenttime )
  {
    /* wait for timestamp */
    while( m_presenttime > GetTickCount() && !CThread::m_bStop ) Sleep(1);
    m_pDevice->Present( NULL, NULL, NULL, NULL );
  }
  else
  {
#ifdef WIP
    /* if no present time, assume we are in a hurry */
    /* try to present first field directly          */
    DWORD interval;
    m_pDevice->GetRenderState(D3DRS_PRESENTATIONINTERVAL, &interval);
    m_pDevice->SetRenderState(D3DRS_PRESENTATIONINTERVAL, D3DPRESENT_INTERVAL_IMMEDIATE);
    m_pDevice->Present( NULL, NULL, NULL, NULL );
    SetRenderState(D3DRS_PRESENTATIONINTERVAL, interval);
#endif
  }

  /* render second field */
  if( m_presentfield == FS_EVEN )
    m_pRenderer->RenderUpdate(true, RENDER_FLAG_ODD | RENDER_FLAG_NOLOCK, 255);
  else
    m_pRenderer->RenderUpdate(true, RENDER_FLAG_EVEN | RENDER_FLAG_NOLOCK, 255);

  m_pDevice->Present( NULL, NULL, NULL, NULL );
}

void CXBox360RenderManager::PresentBlend()
{
  CSingleLock lock(CServiceBroker::GetWinSystem()->GetGfxContext());

  if( m_presentfield == FS_EVEN )
  {
    m_pRenderer->RenderUpdate(true, RENDER_FLAG_EVEN | RENDER_FLAG_NOOSD, 255);
    m_pRenderer->RenderUpdate(false, RENDER_FLAG_ODD, 128);
  }
  else
  {
    m_pRenderer->RenderUpdate(true, RENDER_FLAG_ODD | RENDER_FLAG_NOOSD, 255);
    m_pRenderer->RenderUpdate(false, RENDER_FLAG_EVEN, 128);
  }


  /* wait for timestamp */
  while( m_presenttime > GetTickCount() && !CThread::m_bStop ) Sleep(1);

  m_pDevice->Present( NULL, NULL, NULL, NULL );
}

/* renders the two fields as one, but doing fieldbased *
 * scaling then reinterlaceing resulting image         */
void CXBox360RenderManager::PresentWeave()
{
  CSingleLock lock(CServiceBroker::GetWinSystem()->GetGfxContext());

  m_pRenderer->RenderUpdate(true, RENDER_FLAG_BOTH, 255);

  /* wait for timestamp */
  while( m_presenttime > GetTickCount() && !CThread::m_bStop ) Sleep(1);

  m_pDevice->Present( NULL, NULL, NULL, NULL );
}

void CXBox360RenderManager::Process()
{
  CLog::Log(LOGINFO, "Starting async renderer thread");
  float actualdelay = (float)m_presentdelay;

  SetPriority(THREAD_PRIORITY_TIME_CRITICAL);
  while( !m_bStop )
  {
    //Wait for new frame or an stop event
    m_eventFrame.Wait();
    if( m_bStop )
    {
      return;
    }

    DWORD dwTimeStamp = GetTickCount();
    try
    {
      CSharedLock lock(m_sharedSection);
      CSingleLock lock2(CServiceBroker::GetWinSystem()->GetGfxContext());

      const CApplicationComponents &components = CServiceBroker::GetAppComponents();
      const boost::shared_ptr<const CApplicationPlayer> appPlayer = components.GetComponent<CApplicationPlayer>();
      if( m_pRenderer && CServiceBroker::GetWinSystem()->GetGfxContext().IsFullScreenVideo() && !appPlayer->IsPaused() )
        Present();
    }
    catch(...)
    {
      CLog::Log(LOGERROR, "CXBox360Renderer::Process() - Exception thrown in flippage");
    }
    m_eventPresented.Set();

    const int TC = 100; /* time (frame) constant for convergence */
    actualdelay = ( actualdelay * (TC-1) + (GetTickCount() - dwTimeStamp) ) / TC;
  }
}
