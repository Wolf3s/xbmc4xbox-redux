/*
 *  Copyright (C) 2005-2026
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "include.h"
#include "GUITextureD3D9.h"

#include "ServiceBroker.h"
#include "TextureD3D9.h"
#include "windowing/GraphicContext.h"

// Vertex shader - passes through both texture coordinate sets
const char* g_strVertexShader =
    " float4x4 matWVP : register(c0);              "
    "                                              "
    " struct VS_IN                                 "
    " {                                            "
    "     float4 ObjPos   : POSITION;              "
    "     float2 TexCoord : TEXCOORD0;             "
    "     float2 TexCoord2 : TEXCOORD1;            "
    " };                                           "
    "                                              "
    " struct VS_OUT                                "
    " {                                            "
    "     float4 ProjPos  : POSITION;              "
    "     float2 TexCoord : TEXCOORD0;             "
    "     float2 TexCoord2 : TEXCOORD1;            "
    " };                                           "
    "                                              "
    " VS_OUT main( VS_IN In )                      "
    " {                                            "
    "     VS_OUT Out;                              "
    "     Out.ProjPos = mul( matWVP, In.ObjPos );  "
    "     Out.TexCoord = float2(clamp(In.TexCoord.x, 0.0, 1.0), clamp(In.TexCoord.y, 0.0, 1.0)); "
    "     Out.TexCoord2 = In.TexCoord2;            "
    "     return Out;                              "
    " }                                            ";

// Pixel shader - single texture
const char* g_strPixelShader =
    " float InputAlpha : register(c10);             "
    " sampler2D InputTexture : register(S0);        "
    "                                               "
    " float4 main(float2 uv : TEXCOORD0) : COLOR    "
    " {                                             "
    "    float4 color = tex2D( InputTexture, uv.xy);"
    "    color[3] = InputAlpha * color[3];          "
    "    return color;                              "
    " }                                             ";

// Pixel shader - with diffuse texture (used for effects like mirror reflections)
const char* g_strPixelShaderDiffuse =
    " float InputAlpha : register(c10);             "
    " sampler2D InputTexture : register(S0);        "
    " sampler2D DiffuseTexture : register(S1);      "
    "                                               "
    " float4 main(float2 uv : TEXCOORD0,            "
    "             float2 uv2 : TEXCOORD1) : COLOR   "
    " {                                             "
    "    float4 color = tex2D( InputTexture, uv.xy);"
    "    float4 diff = tex2D( DiffuseTexture, uv2.xy);"
    "    color *= diff;                             "
    "    color[3] = InputAlpha * color[3];          "
    "    return color;                              "
    " }                                             ";

CGUITexture* CGUITextureD3D9::CreateTexture(
    float posX, float posY, float width, float height, const CTextureInfo& texture)
{
  return new CGUITextureD3D9(posX, posY, width, height, texture);
}

CGUITextureD3D9::CGUITextureD3D9(
    float posX, float posY, float width, float height, const CTextureInfo& texture)
  : CGUITexture(posX, posY, width, height, texture)
{
}

CGUITextureD3D9::CGUITextureD3D9(const CGUITextureD3D9& texture)
  : CGUITexture(texture.m_posX, texture.m_posY, texture.m_width, texture.m_height, texture.m_info)
{
}

CGUITextureD3D9* CGUITextureD3D9::Clone() const
{
  return new CGUITextureD3D9(*this);
}

void CGUITextureD3D9::ResetStateCache()
{
	s_pLastPixelShader = NULL;
	s_bLastHadDiffuse = false;
	s_bVertexStateSet = false;
}

void CGUITextureD3D9::AllocateShared(LPDIRECT3DDEVICE9 pDevice)
{
	if (s_bSharedAllocated || !pDevice)
		return;

	// Compile vertex shader
	ID3DXBuffer* pVertexShaderCode = NULL;
	ID3DXBuffer* pVertexErrorMsg = NULL;

	D3DXCompileShader( g_strVertexShader,
                       ( UINT )strlen( g_strVertexShader ),
                       NULL, NULL, "main", "vs_2_0", 0,
                       &pVertexShaderCode, &pVertexErrorMsg, NULL );

	pDevice->CreateVertexShader( ( DWORD* )pVertexShaderCode->GetBufferPointer(), &s_pVertexShader );

	// Compile pixel shader
	ID3DXBuffer* pPixelShaderCode = NULL;
	ID3DXBuffer* pPixelErrorMsg = NULL;

	D3DXCompileShader( g_strPixelShader,
                       ( UINT )strlen( g_strPixelShader ),
                       NULL, NULL, "main", "ps_2_0", 0,
                       &pPixelShaderCode, &pPixelErrorMsg, NULL );

	pDevice->CreatePixelShader( ( DWORD* )pPixelShaderCode->GetBufferPointer(), &s_pPixelShader );

	// Compile diffuse pixel shader
	ID3DXBuffer* pPixelShaderDiffuseCode = NULL;
	ID3DXBuffer* pPixelDiffuseErrorMsg = NULL;

	D3DXCompileShader( g_strPixelShaderDiffuse,
                       ( UINT )strlen( g_strPixelShaderDiffuse ),
                       NULL, NULL, "main", "ps_2_0", 0,
                       &pPixelShaderDiffuseCode, &pPixelDiffuseErrorMsg, NULL );

	pDevice->CreatePixelShader( ( DWORD* )pPixelShaderDiffuseCode->GetBufferPointer(), &s_pPixelShaderDiffuse );

	// Create shared vertex declaration
	static const D3DVERTEXELEMENT9 VertexElements[] =
	{
		{ 0,  0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
		{ 0, 12, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0 },
		{ 0, 20, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 1 },
		D3DDECL_END()
	};

	pDevice->CreateVertexDeclaration( VertexElements, &s_pVertexDecl );

	// Release compile buffers
	if (pVertexShaderCode) pVertexShaderCode->Release();
	if (pVertexErrorMsg) pVertexErrorMsg->Release();
	if (pPixelShaderCode) pPixelShaderCode->Release();
	if (pPixelErrorMsg) pPixelErrorMsg->Release();
	if (pPixelShaderDiffuseCode) pPixelShaderDiffuseCode->Release();
	if (pPixelDiffuseErrorMsg) pPixelDiffuseErrorMsg->Release();

	s_bSharedAllocated = true;
}

void CGUITextureD3D9::Allocate()
{
  LPDIRECT3DDEVICE9 p3DDevice = CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice();

  if (!m_pd3dDevice)
		return;

  // Ensure shared resources are created (shaders, vertex declaration)
  AllocateShared(p3DDevice);
}

void CGUITextureD3D9::Free()
{
	// No per-instance GPU resources to release
}


void CGUITextureD3D9::Begin(UTILS::COLOR::Color color)
{
  boost::shared_ptr<CTextureD3D9> texture = m_texture.m_textures[m_currentFrame];
  LPDIRECT3DDEVICE9 p3DDevice = CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice();

  // Set state to render the image
  p3DDevice->SetTexture( 0, texture->GetTextureObject() );

  bool hasDiffuse = m_diffuse.size() > 0;

  if (hasDiffuse)
  {
	  p3DDevice->SetTexture( 1, m_diffuse.m_textures[0]->GetTextureObject() );

	// Only set diffuse sampler states if previous texture didn't have diffuse
	if (!s_bLastHadDiffuse)
	{
	  p3DDevice->SetSamplerState(1, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
	  p3DDevice->SetSamplerState(1, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
	}
  }

	// Render states and stage 0 sampler states are set once per frame
	// in CGraphicContext::ApplyStateBlock()

	// Set vertex declaration and vertex shader once per frame
   if (!s_bVertexStateSet)
   {
	  p3DDevice->SetVertexDeclaration(s_pVertexDecl);
	  p3DDevice->SetVertexShader(s_pVertexShader);
	  s_bVertexStateSet = true;
   }

  // Only change pixel shader if it differs from last texture's shader
  IDirect3DPixelShader9* pDesiredShader = hasDiffuse ? s_pPixelShaderDiffuse : s_pPixelShader;
  if (pDesiredShader != s_pLastPixelShader)
  {
		p3DDevice->SetPixelShader(pDesiredShader);
		s_pLastPixelShader = pDesiredShader;
  }

  s_bLastHadDiffuse = hasDiffuse;
  m_col = color;
}

void CGUITextureD3D9::End()
{
  LPDIRECT3DDEVICE9 p3DDevice = CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice();
  // unset the texture and palette or the texture caching crashes because the runtime still has a reference
  CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->SetTexture( 0, NULL );
  if (m_diffuse.size())
    CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->SetTexture( 1, NULL );
}

void CGUITextureD3D9::Draw(float *x, float *y, float *z, const CRect &texture, const CRect &diffuse, int orientation)
{
  struct CUSTOMVERTEX {
      FLOAT x, y, z;
      DWORD color;
      FLOAT tu, tv;   // Texture coordinates
      FLOAT tu2, tv2;
  };

  // D3D aligns to half pixel boundaries
  for (int i = 0; i < 4; i++)
  {
    x[i] -= 0.5f;
    y[i] -= 0.5f;
  };

  CUSTOMVERTEX verts[4];
  verts[0].x = x[0]; verts[0].y = y[0]; verts[0].z = z[0];
  verts[0].tu = texture.x1;   verts[0].tv = texture.y1;
  verts[0].tu2 = diffuse.x1;  verts[0].tv2 = diffuse.y1;
  verts[0].color = m_col;

  verts[1].x = x[1]; verts[1].y = y[1]; verts[1].z = z[1];
  if (orientation & 4)
  {
    verts[1].tu = texture.x1;
    verts[1].tv = texture.y2;
  }
  else
  {
    verts[1].tu = texture.x2;
    verts[1].tv = texture.y1;
  }
  if (m_info.orientation & 4)
  {
    verts[1].tu2 = diffuse.x1;
    verts[1].tv2 = diffuse.y2;
  }
  else
  {
    verts[1].tu2 = diffuse.x2;
    verts[1].tv2 = diffuse.y1;
  }
  verts[1].color = m_col;

  verts[2].x = x[2]; verts[2].y = y[2]; verts[2].z = z[2];
  verts[2].tu = texture.x2;   verts[2].tv = texture.y2;
  verts[2].tu2 = diffuse.x2;  verts[2].tv2 = diffuse.y2;
  verts[2].color = m_col;

  verts[3].x = x[3]; verts[3].y = y[3]; verts[3].z = z[3];
  if (orientation & 4)
  {
    verts[3].tu = texture.x2;
    verts[3].tv = texture.y1;
  }
  else
  {
    verts[3].tu = texture.x1;
    verts[3].tv = texture.y2;
  }
  if (m_info.orientation & 4)
  {
    verts[3].tu2 = diffuse.x2;
    verts[3].tv2 = diffuse.y1;
  }
  else
  {
    verts[3].tu2 = diffuse.x1;
    verts[3].tv2 = diffuse.y2;
  }
  verts[3].color = m_col;

  CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, verts, sizeof(CUSTOMVERTEX));
}

void CGUITextureD3D9::DrawQuad(const CRect& rect,
                              UTILS::COLOR::Color color,
                              CTextureD3D9* texture,
                              const CRect* texCoords)
{
  struct CUSTOMVERTEX {
      FLOAT x, y, z;
      DWORD color;
      FLOAT tu, tv;   // Texture coordinates
      FLOAT tu2, tv2;
  };

  LPDIRECT3DDEVICE9 p3DDevice = CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice();
#ifndef __XBOX_360__
  if (texture)
  {
    // Set state to render the image
    p3DDevice->SetTexture( 0, texture->GetTextureObject() );
    p3DDevice->SetSamplerState( 0, D3DTSS_COLOROP, D3DTOP_MODULATE );
    p3DDevice->SetTextureStageState( 0, D3DTSS_COLORARG1, D3DTA_TEXTURE );
    p3DDevice->SetTextureStageState( 0, D3DTSS_COLORARG2, D3DTA_DIFFUSE );
    p3DDevice->SetTextureStageState( 0, D3DTSS_ALPHAOP, D3DTOP_MODULATE );
    p3DDevice->SetTextureStageState( 0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE );
    p3DDevice->SetTextureStageState( 0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE );
    p3DDevice->SetTextureStageState( 1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    p3DDevice->SetTextureStageState( 1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
  }
  else
    p3DDevice->SetTexture( 0, NULL );

  p3DDevice->SetRenderState( D3DRS_ALPHATESTENABLE, TRUE );
  p3DDevice->SetRenderState( D3DRS_ALPHAREF, 0 );
  p3DDevice->SetRenderState( D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL );
  p3DDevice->SetRenderState( D3DRS_ZENABLE, FALSE );
  p3DDevice->SetRenderState( D3DRS_FOGENABLE, FALSE );
  p3DDevice->SetRenderState( D3DRS_FOGTABLEMODE, D3DFOG_NONE );
  p3DDevice->SetRenderState( D3DRS_FILLMODE, D3DFILL_SOLID );
  p3DDevice->SetRenderState( D3DRS_CULLMODE, D3DCULL_NONE );
  p3DDevice->SetRenderState( D3DRS_ALPHABLENDENABLE, TRUE );
  p3DDevice->SetRenderState( D3DRS_SRCBLEND, D3DBLEND_SRCALPHA );
  p3DDevice->SetRenderState( D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA );
  p3DDevice->SetRenderState( D3DRS_LIGHTING, FALSE);

#ifdef HAS_XBOX_D3D
  p3DDevice->SetRenderState( D3DRS_YUVENABLE, FALSE);
#endif
  p3DDevice->SetVertexShader( D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX2 );

  CRect coords = texCoords ? *texCoords : CRect(0.0f, 0.0f, 1.0f, 1.0f);
  CUSTOMVERTEX verts[4] = {
    { rect.x1 - 0.5f, rect.y1 - 0.5f, 0, color, coords.x1, coords.y1, 0, 0 },
    { rect.x2 - 0.5f, rect.y1 - 0.5f, 0, color, coords.x2, coords.y1, 0, 0 },
    { rect.x2 - 0.5f, rect.y2 - 0.5f, 0, color, coords.x2, coords.y2, 0, 0 },
    { rect.x1 - 0.5f, rect.y2 - 0.5f, 0, color, coords.x1, coords.y2, 0, 0 },
  };
  p3DDevice->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, verts, sizeof(CUSTOMVERTEX));
#endif
  if (texture)
    p3DDevice->SetTexture( 0, NULL );
}
