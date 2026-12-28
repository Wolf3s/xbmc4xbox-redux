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
#include "XB360VideoConfig.h"

#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "utils/log.h"

#include "platform/xbox360/Undocumented.h"

XB360VideoConfig g_videoConfig;

XB360VideoConfig::XB360VideoConfig()
{
  bHasPAL = false;
  bHasNTSC = false;
  XMemSet(&m_dwVideoFlags, 0, sizeof(XVIDEO_MODE)); 
  XGetVideoMode(&m_XVideo);
}

XB360VideoConfig::~XB360VideoConfig()
{}

void XB360VideoConfig::OnSettingsLoaded()
{
  if (HasWidescreen())
    CServiceBroker::GetSettingsComponent()->GetSettings()->SetInt(CSettings::SETTING_VIDEOSCREEN_ASPECT, VIDEO_WIDESCREEN);
  else
    CServiceBroker::GetSettingsComponent()->GetSettings()->SetInt(CSettings::SETTING_VIDEOSCREEN_ASPECT, VIDEO_NORMAL);
  CServiceBroker::GetSettingsComponent()->GetSettings()->SetBool(CSettings::SETTING_VIDEOSCREEN_HD480p, Has480p());
  CServiceBroker::GetSettingsComponent()->GetSettings()->SetBool(CSettings::SETTING_VIDEOSCREEN_HD720p, Has720p());
  CServiceBroker::GetSettingsComponent()->GetSettings()->SetBool(CSettings::SETTING_VIDEOSCREEN_HD1080i, Has1080i());
}

bool XB360VideoConfig::HasPAL() const
{
  return XC_VIDEO_STANDARD_PAL_I;
}


bool XB360VideoConfig::HasNTSC() const
{
#ifdef HAS_XBOX_D3D
  return !HasPAL();
#else
  return true;
#endif
}

bool XB360VideoConfig::HasWidescreen() const
{
#ifdef HAS_XBOX_D3D
  return (m_dwVideoFlags & XC_VIDEO_FLAGS_WIDESCREEN) != 0;
#else
  return true;
#endif
}

bool XB360VideoConfig::Has480p() const
{
#ifdef HAS_XBOX_D3D
  return (m_dwVideoFlags & XC_VIDEO_FLAGS_HDTV_480p) != 0;
#else
  return true;
#endif
}

bool XB360VideoConfig::Has720p() const
{
#ifdef HAS_XBOX_D3D
  return (m_dwVideoFlags & XC_VIDEO_FLAGS_HDTV_720p) != 0;
#else
  return true;
#endif
}

bool XB360VideoConfig::Has1080i() const
{
#ifdef HAS_XBOX_D3D
  return (m_dwVideoFlags & XC_VIDEO_FLAGS_HDTV_1080i) != 0;
#else
  return true;
#endif
}

void XB360VideoConfig::GetModes(LPDIRECT3D9 pD3D)
{
  bHasPAL = false;
  bHasNTSC = false;
  DWORD numModes = pD3D->GetAdapterCount();
  D3DDISPLAYMODE mode;
  CLog::Log(LOGINFO, "Available videomodes:");
  for ( DWORD i = 0; i < numModes; i++ )
  {
    // Skip modes we don't care about
    if ( mode.Format != D3DFMT_LIN_A8R8G8B8 )
      continue;

    // ignore 640 wide modes
    if ( mode.Width < 720)
      continue;

    // If we get here, we found an acceptable mode
    CLog::Log(LOGINFO, "Found mode: %ix%i at %iHz", mode.Width, mode.Height, mode.RefreshRate);
    if (mode.Width == 720 && mode.Height == 576 && mode.RefreshRate == 50)
      bHasPAL = true;
    if (mode.Width == 720 && mode.Height == 480 && mode.RefreshRate == 60)
      bHasNTSC = true;
  }
}

RESOLUTION XB360VideoConfig::GetSafeMode() const
{
  if (HasPAL()) return RES_PAL_4x3;
  return RES_NTSC_4x3;
}

RESOLUTION XB360VideoConfig::GetBestMode() const
{
  RESOLUTION bestRes = RES_INVALID;
  RESOLUTION resolutions[] = {RES_HDTV_1080i, RES_HDTV_720p, RES_HDTV_720p_60hz, RES_HDTV_480p_16x9, RES_HDTV_480p_4x3, RES_NTSC_16x9, RES_NTSC_4x3, RES_PAL_16x9, RES_PAL_4x3, RES_INVALID};
  UCHAR i = 0;
  while (resolutions[i] != RES_INVALID)
  {
    if (IsValidResolution(resolutions[i]))
    {
      bestRes = resolutions[i];
      break;
    }
    i++;
  }
  return bestRes;
}

bool XB360VideoConfig::IsValidResolution(RESOLUTION res) const
{
  bool bCanDoWidescreen = HasWidescreen();
  if (HasPAL())
  {
    if (res == RES_PAL_4x3) return true;
    if (res == RES_PAL_16x9 && bCanDoWidescreen) return true;
  }
  if (HasNTSC())
  {
    if (res == RES_NTSC_4x3) return true;
    if (res == RES_NTSC_16x9 && bCanDoWidescreen) return true;
    if (res == RES_HDTV_480p_4x3 && Has480p()) return true;
    if (res == RES_HDTV_480p_16x9 && Has480p() && bCanDoWidescreen) return true;
    if (res == RES_HDTV_720p && Has720p()) return true;
    if (res == RES_HDTV_1080i && Has1080i()) return true;
  }
  return false;
}

//pre: XBVideoConfig::GetModes has been called before this function
RESOLUTION XB360VideoConfig::GetInitialMode(LPDIRECT3D9 pD3D, D3DPRESENT_PARAMETERS *p3dParams)
{
  bool bHasPal = HasPAL();
  DWORD numModes = pD3D->GetAdapterCount();
  D3DDISPLAYMODE mode;
  for ( DWORD i = 0; i < numModes; i++ )
  {
#ifdef HAS_XBOX_D3D
    // Skip modes we don't care about
    if ( mode.Format != D3DFMT_LIN_A8R8G8B8 )
      continue;
#endif
    // ignore 640 wide modes
    if ( mode.Width < 720)
      continue;

    p3dParams->BackBufferWidth = mode.Width;
    p3dParams->BackBufferHeight = mode.Height;
    p3dParams->FullScreen_RefreshRateInHz = mode.RefreshRate;
#ifdef HAS_XBOX_D3D
    p3dParams->Flags = 0;
#endif
    if ((bHasPal) && ((mode.Height != 576) || (mode.RefreshRate != 50)))
    {
      continue;
    }
    //take the first available mode
#ifdef HAS_XBOX_D3D
    if (!HasWidescreen())
    {
      break;
    }
    if (HasWidescreen())
    {
      break;
    }
#endif
  }

  if (HasPAL())
  {
    if (HasWidescreen())
    {
      return RES_PAL_16x9;
    }
    else
    {
      return RES_PAL_4x3;
    }
  }
  if (HasWidescreen())
  {
    return RES_NTSC_16x9;
  }
  else
  {
    return RES_NTSC_4x3;
  }
}

void XB360VideoConfig::PrintInfo() const
{
#ifdef HAS_XBOX_D3D
  std::string strAVFlags;
  if (HasWidescreen()) strAVFlags += "Widescreen,";
  if (Has480p()) strAVFlags += "480p,";
  if (Has720p()) strAVFlags += "720p,";
  if (Has1080i()) strAVFlags += "1080i,";
  if (strAVFlags.size() > 1) strAVFlags = strAVFlags.substr(0, strAVFlags.size() - 1);
  CLog::Log(LOGINFO, "AV Flags: %s", strAVFlags.c_str());
#endif
}

bool XB360VideoConfig::NeedsSave()
{
  return false; // TODO: See if needs saving on real hardware, testers needed.
}

void XB360VideoConfig::Set480p(bool bEnable)
{
#ifdef HAS_XBOX_D3D
  if (bEnable)
    m_dwVideoFlags |= XC_VIDEO_FLAGS_HDTV_480p;
  else
    m_dwVideoFlags &= ~XC_VIDEO_FLAGS_HDTV_480p;
#endif
}

void XB360VideoConfig::Set720p(bool bEnable)
{
#ifdef HAS_XBOX_D3D
  if (bEnable)
    m_dwVideoFlags |= XC_VIDEO_FLAGS_HDTV_720p;
  else
    m_dwVideoFlags &= ~XC_VIDEO_FLAGS_HDTV_720p;
#endif
}

void XB360VideoConfig::Set1080i(bool bEnable)
{
#ifdef HAS_XBOX_D3D
  if (bEnable)
    m_dwVideoFlags |= XC_VIDEO_FLAGS_HDTV_1080i;
  else
    m_dwVideoFlags &= ~XC_VIDEO_FLAGS_HDTV_1080i;
#endif
}

void XB360VideoConfig::SetNormal()
{
#ifdef HAS_XBOX_D3D
  m_dwVideoFlags &= ~XC_VIDEO_FLAGS_WIDESCREEN;
#endif
}

void XB360VideoConfig::SetWidescreen(bool bEnable)
{
#ifdef HAS_XBOX_D3D
  m_dwVideoFlags &= ~XC_VIDEO_FLAGS_WIDESCREEN;
#endif
}

void XB360VideoConfig::Save()
{
  if (!NeedsSave()) return;
#if defined(HAS_XBOX_D3D) && !defined(__XBOX_360__)
  // update the EEPROM settings
  DWORD type = REG_DWORD;
  DWORD eepVideoFlags, size;

  // Video flags do not exactly match the flags variable in the EEPROM
  // To account for this, we get the actual value straight from the EEPROM (or shadow),
  // and shift the flags to their proper location in the EEPROM variable.

  ExQueryNonVolatileSetting(XC_VIDEO_FLAGS, &type, (PULONG)&eepVideoFlags, 4, &size);

  eepVideoFlags &= ~(0x5F << 16);
  eepVideoFlags |= ((m_dwVideoFlags & 0x5F) << 16);

  ExSaveNonVolatileSetting(XC_VIDEO_FLAGS, &type, (PULONG)&eepVideoFlags, 4);
#endif
}
