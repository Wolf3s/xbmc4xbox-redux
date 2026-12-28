/*
 *  Copyright (C) 2023 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "imagefiles/SpecialImageFileLoader.h"

#include <boost/array.hpp>
#include <string>

#ifdef __XBOX_360__
class CTextureD3D9;
#else
class CTextureD3D8;
#endif

namespace IMAGE_FILES
{
class CSpecialImageLoaderFactory
{
public:
  CSpecialImageLoaderFactory();

#ifdef __XBOX_360__
  boost::movelib::unique_ptr<CTextureD3D9> Load(const std::string& specialType,
                                 const std::string& filePath,
                                 unsigned int preferredWidth,
                                 unsigned int preferredHeight) const;
#else
  boost::movelib::unique_ptr<CTextureD3D8> Load(const std::string& specialType,
                                 const std::string& filePath,
                                 unsigned int preferredWidth,
                                 unsigned int preferredHeight) const;
#endif

private:
  boost::array<boost::movelib::unique_ptr<ISpecialImageFileLoader>, 5> m_specialImageLoaders;
};
} // namespace IMAGE_FILES
