/*
 *  Copyright (C) 2023 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "imagefiles/SpecialImageFileLoader.h"

namespace VIDEO
{
/*!
 * @brief Generates a texture for a thumbnail of a video chapter.
*/
class CVideoChapterImageFileLoader : public IMAGE_FILES::ISpecialImageFileLoader
{
public:
  CVideoChapterImageFileLoader() {}
  virtual ~CVideoChapterImageFileLoader() {}

  virtual bool CanLoad(const std::string& specialType) const;
#ifdef __XBOX_360__
  virtual boost::movelib::unique_ptr<CTextureD3D9> Load(const std::string& specialType,
                                 const std::string& goofyChapterPath,
                                 unsigned int preferredWidth,
                                 unsigned int preferredHeight) const;
#else
  virtual boost::movelib::unique_ptr<CTextureD3D8> Load(const std::string& specialType,
                                 const std::string& goofyChapterPath,
                                 unsigned int preferredWidth,
                                 unsigned int preferredHeight) const;
#endif
};

} // namespace VIDEO
