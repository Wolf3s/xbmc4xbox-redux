/*
 *  Copyright (C) 2005-2026
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "GUITexture.h"
#include "utils/ColorUtils.h"

class CGUITextureD3D9 : public CGUITexture
{
public:
  static CGUITexture* CreateTexture(
      float posX, float posY, float width, float height, const CTextureInfo& texture);

  static void DrawQuad(const CRect& coords,
                       UTILS::COLOR::Color color,
                       CTextureD3D9* texture = NULL,
                       const CRect* texCoords = NULL);

  CGUITextureD3D9(float posX, float posY, float width, float height, const CTextureInfo& texture);
  virtual ~CGUITextureD3D9() {}

  // Shared GPU resources (compiled once, used by all instances)
  static void AllocateShared(LPDIRECT3DDEVICE9 pDevice);
  static void FreeShared();
  // Call once per frame (from ApplyStateBlock) to reset the state cache
  static void ResetStateCache();

  virtual CGUITextureD3D9* Clone() const;

protected:
  virtual void Allocate();
  virtual void Free();
  virtual void Begin(UTILS::COLOR::Color color);
  virtual void Draw(float *x, float *y, float *z, const CRect &texture, const CRect &diffuse, int orientation);
  virtual void End();

private:
  CGUITextureD3D9(const CGUITextureD3D9& texture);

  LPDIRECT3DDEVICE9 m_pd3dDevice;

  // Shared static resources
  static IDirect3DVertexDeclaration9*	s_pVertexDecl;
  static IDirect3DVertexShader9*		s_pVertexShader;
  static IDirect3DPixelShader9*			s_pPixelShader;
  static IDirect3DPixelShader9*			s_pPixelShaderDiffuse;
  static bool							s_bSharedAllocated;

  // State cache - Avoids redundant GPU state changes between consecutive textures
  static IDirect3DPixelShader9*			s_pLastPixelShader;
  static bool							s_bLastHadDiffuse;
  static bool							s_bVertexStateSet;

  UTILS::COLOR::Color m_col;
};

