/*
 *  Copyright (C) 2023 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "SpecialImageLoaderFactory.h"

#ifdef __XBOX_360__
#include "guilib/TextureD3D9.h"
#else
#include "guilib/TextureD3D8.h"
#endif
#include "music/MusicEmbeddedImageFileLoader.h"
#include "pictures/PictureFolderImageFileLoader.h"
#include "video/VideoChapterImageFileLoader.h"
#include "video/VideoEmbeddedImageFileLoader.h"
#include "video/VideoGeneratedImageFileLoader.h"

using namespace IMAGE_FILES;

CSpecialImageLoaderFactory::CSpecialImageLoaderFactory()
{
  m_specialImageLoaders[0] = boost::movelib::unique_ptr<ISpecialImageFileLoader>(new VIDEO::CVideoEmbeddedImageFileLoader);
  m_specialImageLoaders[1] = boost::movelib::unique_ptr<ISpecialImageFileLoader>(new MUSIC_INFO::CMusicEmbeddedImageFileLoader);
  m_specialImageLoaders[2] = boost::movelib::unique_ptr<ISpecialImageFileLoader>(new VIDEO::CVideoGeneratedImageFileLoader);
  m_specialImageLoaders[3] = boost::movelib::unique_ptr<ISpecialImageFileLoader>(new CPictureFolderImageFileLoader);
  m_specialImageLoaders[4] = boost::movelib::unique_ptr<ISpecialImageFileLoader>(new VIDEO::CVideoChapterImageFileLoader);
}

#ifdef __XBOX_360__
boost::movelib::unique_ptr<CTextureD3D9> CSpecialImageLoaderFactory::Load(const std::string& specialType,
                                                           const std::string& filePath,
                                                           unsigned int preferredWidth,
                                                           unsigned int preferredHeight) const
{
  if (specialType.empty())
    return boost::movelib::unique_ptr<CTextureD3D9>();
  for (boost::array<boost::movelib::unique_ptr<ISpecialImageFileLoader>, 5>::const_iterator loader = m_specialImageLoaders.begin(); loader != m_specialImageLoaders.end(); ++loader)
  {
    if ((*loader)->CanLoad(specialType))
    {
      boost::movelib::unique_ptr<CTextureD3D9> val = (*loader)->Load(specialType, filePath, preferredWidth, preferredHeight);
      if (val)
        return boost::move(val);
    }
  }
  return boost::movelib::unique_ptr<CTextureD3D9>();
}
#else
boost::movelib::unique_ptr<CTextureD3D8> CSpecialImageLoaderFactory::Load(const std::string& specialType,
                                                           const std::string& filePath,
                                                           unsigned int preferredWidth,
                                                           unsigned int preferredHeight) const
{
  if (specialType.empty())
    return boost::movelib::unique_ptr<CTextureD3D8>();
  for (boost::array<boost::movelib::unique_ptr<ISpecialImageFileLoader>, 5>::const_iterator loader = m_specialImageLoaders.begin(); loader != m_specialImageLoaders.end(); ++loader)
  {
    if ((*loader)->CanLoad(specialType))
    {
      boost::movelib::unique_ptr<CTextureD3D8> val = (*loader)->Load(specialType, filePath, preferredWidth, preferredHeight);
      if (val)
        return boost::move(val);
    }
  }
  return boost::movelib::unique_ptr<CTextureD3D8>();
}
#endif