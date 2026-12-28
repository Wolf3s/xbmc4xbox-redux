/*
 *  Copyright (C) 2026 Andre Guilherme
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "application/IApplicationComponent.h"
#include "storage/DetectDVDType.h"

#include "platform/xbox360/threads/Idle.h"

class CGUITextLayout;
class CFileItem;

/*!
 * \brief Class handling application support for audio volume management.
 */
class CApplicationXbox360 : public IApplicationComponent
{
public:
  CApplicationXbox360();

  void OnCreate();

  float GetCPUUsage();

  bool Load(const TiXmlNode* settings);
  bool Save(TiXmlNode* settings) const;
  bool OnSettingChanged(const CSetting& setting);
  bool OnSettingAction(const CSetting& setting);

  /*!
   \brief Configure temperature, fan speed, initialize LCD, etc.
   */
  void StartServices();
  void StopServices();

private:
  MEDIA_DETECT::CDetectDVDMedia m_DetectDVDType;
  CIdleThread m_idleThread;

  CGUITextLayout *m_debugLayout;
};
