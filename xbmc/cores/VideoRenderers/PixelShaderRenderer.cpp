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
 
#include "PixelShaderRenderer.h"

#ifdef __XBOX_360__
CPixelShaderRenderer::CPixelShaderRenderer(LPDIRECT3DDEVICE9 pDevice)
    : CXBox360Renderer(pDevice)
#else
CPixelShaderRenderer::CPixelShaderRenderer(LPDIRECT3DDEVICE8 pDevice)
    : CXBoxRenderer(pDevice)
#endif
{
}

bool CPixelShaderRenderer::Configure(unsigned int width, unsigned int height, unsigned int d_width, unsigned int d_height, float fps, unsigned flags)
{
#ifdef __XBOX_360__
  if(!CXBox360Renderer::Configure(width, height, d_width, d_height, fps, flags))
    return false;
#else
  if(!CXBoxRenderer::Configure(width, height, d_width, d_height, fps, flags))
    return false;
#endif

  m_bConfigured = true;
  return true;
}


void CPixelShaderRenderer::Render(DWORD flags)
{
#ifdef __XBOX_360__
  CXBox360Renderer::Render(flags);
#else
  // this is the low memory renderer
  RenderLowMem(flags);

  CXBoxRenderer::Render(flags);
#endif
}
