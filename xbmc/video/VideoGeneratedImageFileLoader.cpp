/*
 *  Copyright (C) 2023 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "VideoGeneratedImageFileLoader.h"

#include "DVDFileInfo.h"
#include "FileItem.h"
#include "ServiceBroker.h"
#include "TextureCache.h"
#include "URL.h"
#include "filesystem/DirectoryCache.h"
#ifdef __XBOX_360__
#include "guilib/TextureD3D9.h"
#else
#include "guilib/TextureD3D8.h"
#endif
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "utils/URIUtils.h"
#include "video/VideoInfoTag.h"

bool VIDEO::CVideoGeneratedImageFileLoader::CanLoad(const std::string& specialType) const
{
  return specialType == "video";
}

namespace
{
void SetupRarOptions(CFileItem& item, const std::string& path)
{
  std::string path2(path);
  if (item.IsVideoDb() && item.HasVideoInfoTag())
    path2 = item.GetVideoInfoTag()->m_strFileNameAndPath;
  CURL url(path2);
  std::string opts = url.GetOptions();
  if (opts.find("flags") != std::string::npos)
    return;
  if (opts.size())
    opts += "&flags=8";
  else
    opts = "?flags=8";
  url.SetOptions(opts);
  if (item.IsVideoDb() && item.HasVideoInfoTag())
    item.GetVideoInfoTag()->m_strFileNameAndPath = url.Get();
  else
    item.SetPath(url.Get());
  g_directoryCache.ClearDirectory(url.GetWithoutFilename());
}
} // namespace

#ifdef __XBOX_360__
boost::movelib::unique_ptr<CTextureD3D9> VIDEO::CVideoGeneratedImageFileLoader::Load(
    const std::string& specialType, const std::string& filePath, unsigned int, unsigned int) const
#else
boost::movelib::unique_ptr<CTextureD3D8> VIDEO::CVideoGeneratedImageFileLoader::Load(
    const std::string& specialType, const std::string& filePath, unsigned int, unsigned int) const
#endif
{
  if (!CServiceBroker::GetSettingsComponent()->GetSettings()->GetBool(
          CSettings::SETTING_MYVIDEOS_EXTRACTTHUMB))
  {
#ifdef __XBOX_360__
    return boost::movelib::unique_ptr<CTextureD3D9>();
#else
    return boost::movelib::unique_ptr<CTextureD3D8>();
#endif
  }

  CFileItem item(filePath, false);

  if (URIUtils::IsInRAR(filePath))
    SetupRarOptions(item, filePath);

  CTextureDetails details;
  details.file = CTextureCache::GetCacheFile(item.GetPath()) + ".jpg";
#ifdef __XBOX_360__
  if (CDVDFileInfo::ExtractThumb(item.GetPath(), details, NULL, -1))
  {
    return CTextureD3D9::LoadFromFile(details.file);
  }
  return boost::movelib::unique_ptr<CTextureD3D9>();
#else
  if (CDVDFileInfo::ExtractThumb(item.GetPath(), details, NULL, -1))
  {
    return CTextureD3D8::LoadFromFile(details.file);
  }
  return boost::movelib::unique_ptr<CTextureD3D8>();
#endif
}
