/*
 *  Copyright (C) 2023 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "MusicEmbeddedImageFileLoader.h"

#include "FileItem.h"
#ifdef __XBOX_360__
#include "guilib/TextureD3D9.h"
#else
#include "guilib/TextureD3D8.h"
#endif
#include "music/tags/ImusicInfoTagLoader.h"
#include "music/tags/MusicInfoTag.h"
#include "music/tags/MusicInfoTagLoaderFactory.h"
#include "utils/EmbeddedArt.h"

using namespace MUSIC_INFO;

bool CMusicEmbeddedImageFileLoader::CanLoad(const std::string& specialType) const
{
  return specialType == "music";
}

namespace
{
bool GetEmbeddedThumb(const std::string& path, EmbeddedArt& art)
{
  CFileItem item(path, false);
  boost::movelib::unique_ptr<IMusicInfoTagLoader> loader(CMusicInfoTagLoaderFactory::CreateLoader(item));
  CMusicInfoTag tag;
  if (loader)
    loader->Load(path, tag, &art);

  return !art.Empty();
}
} // namespace

#ifdef __XBOX_360__
boost::movelib::unique_ptr<CTextureD3D9> CMusicEmbeddedImageFileLoader::Load(const std::string& specialType,
                                                              const std::string& filePath,
                                                              unsigned int preferredWidth,
                                                              unsigned int preferredHeight) const
{
  EmbeddedArt art;
  if (GetEmbeddedThumb(filePath, art))
    return CTextureD3D9::LoadFromFileInMemory(&art.m_data[0], art.m_size, art.m_mime, preferredWidth,
                                          preferredHeight);
  return boost::movelib::unique_ptr<CTextureD3D9>();
}
#else
boost::movelib::unique_ptr<CTextureD3D8> CMusicEmbeddedImageFileLoader::Load(const std::string& specialType,
                                                              const std::string& filePath,
                                                              unsigned int preferredWidth,
                                                              unsigned int preferredHeight) const
{
  EmbeddedArt art;
  if (GetEmbeddedThumb(filePath, art))
    return CTextureD3D8::LoadFromFileInMemory(&art.m_data[0], art.m_size, art.m_mime, preferredWidth,
                                          preferredHeight);
  return boost::movelib::unique_ptr<CTextureD3D8>();
}
#endif