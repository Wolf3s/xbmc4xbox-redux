/*
 *  Copyright (C) 2023 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "VideoChapterImageFileLoader.h"

#include "DVDFileInfo.h"
#include "FileItem.h"
#include "ServiceBroker.h"
#include "TextureCache.h"
#ifdef __XBOX_360__
#include "guilib/TextureD3D9.h"
#else
#include "guilib/TextureD3D8.h"
#endif
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "utils/log.h"

bool VIDEO::CVideoChapterImageFileLoader::CanLoad(const std::string& specialType) const
{
  return specialType == "videochapter";
}

#ifdef __XBOX_360__
boost::movelib::unique_ptr<CTextureD3D9> VIDEO::CVideoChapterImageFileLoader::Load(
    const std::string& specialType,
    const std::string& goofyChapterPath,
    unsigned int,
    unsigned int) const
#else
boost::movelib::unique_ptr<CTextureD3D8> VIDEO::CVideoChapterImageFileLoader::Load(
    const std::string& specialType,
    const std::string& goofyChapterPath,
    unsigned int,
    unsigned int) const
#endif
{
  // "goofy" chapter path because these paths don't yet conform to 'image://' path standard

  // 10 = length of "chapter://" string prefix from GUIDialogVideoBookmarks
  size_t lastSlashPos = goofyChapterPath.rfind('/');
  std::string cleanname = goofyChapterPath.substr(10, lastSlashPos - 10);

  int chapterNum = 0;
  try
  {
    chapterNum = atoi(goofyChapterPath.substr(lastSlashPos + 1).c_str());
  }
#ifdef __XBOX_360__
  catch (...)
  {
    // invalid_argument because these paths can come from anywhere
    // out_of_range mostly for the same reason - 32k+ seems high for a chapter count
    return boost::movelib::unique_ptr<CTextureD3D9>();
  }
  if (chapterNum < 1)
  {
    return boost::movelib::unique_ptr<CTextureD3D9>();
  }
#else
  catch (...)
  {
    // invalid_argument because these paths can come from anywhere
    // out_of_range mostly for the same reason - 32k+ seems high for a chapter count
    return boost::movelib::unique_ptr<CTextureD3D8>();
  }
  if (chapterNum < 1)
  {
    return boost::movelib::unique_ptr<CTextureD3D8>();
  }
#endif

  CFileItem item(cleanname, false);
  CTextureDetails details;
  details.file = CTextureCache::GetCacheFile(item.GetPath()) + ".jpg";
#ifdef __XBOX_360__
  if (CDVDFileInfo::ExtractThumb(item.GetPath(), details, NULL, chapterNum))
  {
    return CTextureD3D9::LoadFromFile(details.file);
  }
  return boost::movelib::unique_ptr<CTextureD3D9>();
#else
  if (CDVDFileInfo::ExtractThumb(item.GetPath(), details, NULL, chapterNum))
  {
    return CTextureD3D8::LoadFromFile(details.file);
  }
  return boost::movelib::unique_ptr<CTextureD3D8>();
#endif
}
