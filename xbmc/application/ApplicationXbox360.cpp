/*
 *  Copyright (C) 2026 Andre Guilherme
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "ApplicationXbox360.h"

#include "FileItem.h"
#include "GUIInfoManager.h"
#include "ServiceBroker.h"
#include "Util.h"
#include "addons/Skin.h"
#include "application/Application.h"
#include "application/ApplicationComponents.h"
#include "application/ApplicationPlayer.h"
#include "application/ApplicationPowerHandling.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIControlFactory.h"
#include "guilib/GUIFontManager.h"
#include "guilib/GUITextLayout.h"
#include "guilib/GUIWindowManager.h"
#include "input/ButtonTranslator.h"
#include "music/tags/MusicInfoTag.h"
#include "music/tags/MusicInfoTagLoaderFactory.h"
#include "network/Network.h"
#include "settings/AdvancedSettings.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "settings/lib/Setting.h"
#include "threads/SystemClock.h"
#include "utils/JobManager.h"
#include "utils/MathUtils.h"
#include "utils/StringUtils.h"
#include "utils/Updater.h"
#include "utils/XMLUtils.h"
#include "video/dialogs/GUIDialogVideoOSD.h"
#include "windowing/GraphicContext.h"
#include <xtl.h>

#define AAM_FAST 0
#define AAM_QUIET 1

#define APM_HIPOWER 0
#define APM_LOPOWER 1
#define APM_HIPOWER_STANDBY 2
#define APM_LOPOWER_STANDBY 3

#define LED_PLAYBACK_OFF 0
#define LED_PLAYBACK_VIDEO 1
#define LED_PLAYBACK_MUSIC 2
#define LED_PLAYBACK_VIDEO_MUSIC 3

#define SPIN_DOWN_NONE  0
#define SPIN_DOWN_MUSIC 1
#define SPIN_DOWN_VIDEO 2
#define SPIN_DOWN_BOTH  3

CApplicationXbox360::CApplicationXbox360()
{
  XSetProcessQuantumLength(5); // default is 20ms
  XSetFileCacheSize(256 * 1024); // default is 64KB

  m_DetectDVDType.Create(false, THREAD_MINSTACKSIZE);

  m_debugLayout = NULL;
}

bool CApplicationXbox360::Load(const TiXmlNode* settings)
{
  if (!settings)
    return false;

  return true;
}

bool CApplicationXbox360::Save(TiXmlNode* settings) const
{
  if (!settings)
    return false;

  return true;
}

bool CApplicationXbox360::OnSettingChanged(const CSetting& setting)
{
  const std::string& settingId = setting.GetId();

  if (settingId == CSettings::SETTING_UPDATER_CHECK)
    CServiceBroker::GetJobManager()->AddJob(new CUpdaterJob(false, true), NULL, CJob::PRIORITY_HIGH);
  else if (settingId == CSettings::SETTING_NETWORK_ASSIGNMENT || settingId == CSettings::SETTING_NETWORK_IPADDRESS ||
           settingId == CSettings::SETTING_NETWORK_SUBNET || settingId == CSettings::SETTING_NETWORK_GATEWAY ||
           settingId == CSettings::SETTING_NETWORK_DNS || settingId == CSettings::SETTING_NETWORK_DNS2)
  {
    CServiceBroker::GetNetwork().NetworkMessage(CNetwork::SERVICES_DOWN, 1);
    CServiceBroker::GetNetwork().SetupNetwork();
  }
  else
    return false;

  return true;
}

bool CApplicationXbox360::OnSettingAction(const CSetting& setting)
{
  return false;
}

void CApplicationXbox360::OnCreate()
{
  bool bNeedReboot = false;

  F_VIDEO ForceVideo = VIDEO_NULL;
  F_COUNTRY ForceCountry = COUNTRY_NULL;
  // TODO: add region switching

  if (bNeedReboot)
  {
    CUtil::LaunchXbe("special://xbmcbin/", "default.xbe", NULL, ForceVideo, ForceCountry);
  }
}

float CApplicationXbox360::GetCPUUsage()
{
  return 100.0f - m_idleThread.GetRelativeUsage() * 100.0f;
}

void CApplicationXbox360::StartServices()
{
  // Create idle thread
  if (CServiceBroker::GetSettingsComponent()->GetAdvancedSettings()->m_bPowerSave)
  {
    CLog::Log(LOGINFO, "Using idle thread with HLT (power saving)");
    m_idleThread.Create(false, 0x100);
  }
  else
  {
    CLog::Log(LOGINFO, "Not using idle thread with HLT (no power saving)");
  }
}

void CApplicationXbox360::StopServices()
{
  m_DetectDVDType.StopThread();
  m_idleThread.StopThread();
}
