/*
 *  Copyright (C) 2005-2026 Team Xodi
 *  This file is part of Xodi - https://xodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "XAudio2Sound.h"

#include "AudioContext.h"
#include "ServiceBroker.h"
#include "application/ApplicationComponents.h"
#include "application/ApplicationVolumeHandling.h"
#include "application/ApplicationXbox360.h"
#include "settings/AdvancedSettings.h"
#include "settings/MediaSettings.h"
#include "settings/SettingsComponent.h"
#include "utils/log.h"

#include <stdio.h>

#define CALC_DELAY_START   0
#define CALC_DELAY_STARTED 1
#define CALC_DELAY_DONE    2

static long buffered_bytes = 0;

#define BUFFER CHUNKLEN * 20
#define CHUNKLEN 512

#define MAX_BUFFERS 64

struct SSoundData
{
	int iSize;
	void* pVoid;
	int iStream;  // Stream index for buffer-played callback
};



//***********************************************************************************************
void CALLBACK CXAudio2Sound::StaticStreamCallback(LPVOID pStreamContext, LPVOID pPacketContext, DWORD dwStatus)
{
  CXAudio2Sound* This = (CXAudio2Sound*) pStreamContext;
  This->StreamCallback(pPacketContext, dwStatus);
}


//***********************************************************************************************
void CXAudio2Sound::StreamCallback(LPVOID pPacketContext, DWORD dwStatus)
{
  QueryPerformanceCounter(&m_LastPacketCompletedAt);

  buffered_bytes -= m_dwPacketSize;
  if (buffered_bytes < 0) buffered_bytes = 0;

  if (dwStatus == XMEDIAPACKET_STATUS_SUCCESS && m_VisBuffer)
  {
    if (m_VisBytes + m_dwPacketSize <= m_VisMaxBytes)
    {
      memcpy(m_VisBuffer + m_VisBytes, pPacketContext, m_dwPacketSize);
      m_VisBytes += m_dwPacketSize;
    }
    // COMMENTED by JM 6 April 2005.
    // This causes hardlockups when CLog::Log() then attempts to log.
    // removing the CSingleLock lock(critSec) in CLog::Log() also prevents
    // the lockup, but this is a much better hack-fix.
//    else
//      CLog::Log(LOGDEBUG,"Vis buffer overflow");
  }
}

void CXAudio2Sound::DoWork()
{
  if (m_VisBytes && m_pCallback)
  {
    // Convert to floats
    float buffer[2*512];
    for (int i = 0; i < 2*512; i++)
      buffer[i] = (float)m_VisBuffer[i];
    m_pCallback->OnAudioData(buffer, m_VisBytes);
    m_VisBytes = 0;
  }
}

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////
//***********************************************************************************************
CXAudio2Sound::CXAudio2Sound(IAudioCallback* pCallback, int iChannels, unsigned int uiSamplesPerSec, unsigned int uiBitsPerSample, const char* strAudioCodec, bool bIsMusic)
{
  buffered_bytes = 0;
  m_pCallback = pCallback;

  m_drcTable = NULL;
  m_drcAmount = 0;
  // TODO DRC
  if (!bIsMusic && uiBitsPerSample == 16) SetDynamicRangeCompression((long)(CMediaSettings::GetInstance().GetCurrentVideoSettings().m_VolumeAmplification * 100));

  bool bAudioOnAllSpeakers(false);
//  g_audioContext.SetupSpeakerConfig(iChannels, bAudioOnAllSpeakers,bIsMusic);
  g_audioContext.SetActiveDevice(CAudioContext::XAUDIO2_DEVICE);
  m_pXAudio2=g_audioContext.GetXaudio2Device();

  InitializeCriticalSectionAndSpinCount(&m_CriticalSection, 0x00000400);

  LARGE_INTEGER qwTicksPerSec;
  QueryPerformanceFrequency( &qwTicksPerSec );   // ticks/sec
  m_TicksPerSec = qwTicksPerSec.QuadPart;

  m_bPause = false;
  m_bInitialized = false;
  m_iAudioSkip = 1;
  m_bIsPlaying = false;
  m_bIsAllocated = false;
  m_adwStatus = NULL;
  m_pSourceVoice = NULL;
  m_iCurrentAudioStream = 0;
  m_uiSamplesPerSec = uiSamplesPerSec;
  m_uiBitsPerSample = uiBitsPerSample;
  m_uiChannels = iChannels;
  QueryPerformanceCounter(&m_LastPacketCompletedAt);

  m_bFirstPackets = true;
  m_iCalcDelay = CALC_DELAY_START;
  m_fCurDelay = (FLOAT)0.001;
  m_delay = 1;
  ZeroMemory(&m_wfx, sizeof(m_wfx));
  m_wfx.cbSize = sizeof(m_wfx);

  // we want 1/4th of second worth of data
#if 0 //mplayer is broken on some packets sizes
  m_dwPacketSize = 512; // samples
  m_dwPacketSize *= m_uiChannels * (m_uiBitsPerSample>>3);
#else
  m_dwPacketSize = 768;
#endif
  m_dwNumPackets = m_uiSamplesPerSec * m_uiChannels * (m_uiBitsPerSample>>3);
  m_dwNumPackets /= m_dwPacketSize * 4;

  m_adwStatus = new DWORD[ m_dwNumPackets ];
  m_pbSampleData = new PBYTE[ m_dwNumPackets ];

  m_nCurrentVolume = GetMaximumVolume();

  ZeroMemory(&m_wfxex, sizeof(m_wfxex));

  m_wfxex.Format = m_wfx;
  m_wfxex.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
  m_wfxex.Format.cbSize = sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX) ;
  m_wfxex.Samples.wReserved = 0;
  m_wfxex.SubFormat = KSDATAFORMAT_SUBTYPE_PCM;
  m_wfxex.Format.nChannels       = iChannels;
  m_wfxex.Format.nSamplesPerSec  = uiSamplesPerSec;
  m_wfxex.Format.wBitsPerSample  = uiBitsPerSample;
  m_wfxex.Format.nBlockAlign     = uiBitsPerSample / 8 * iChannels;
  m_wfxex.Format.nAvgBytesPerSec = m_wfxex.Format.nBlockAlign * m_wfxex.Format.nSamplesPerSec;
  m_wfxex.Format.wFormatTag      = WAVE_FORMAT_EXTENSIBLE;
  m_wfxex.Format.cbSize          = sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX) ;
  m_wfxex.SubFormat              = KSDATAFORMAT_SUBTYPE_PCM;  
  m_wfxex.Samples.wValidBitsPerSample = uiBitsPerSample;

  DWORD dwMask[] = 
  {
    SPEAKER_FRONT_CENTER,
    SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT,
    SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT | SPEAKER_FRONT_CENTER,
    SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT | SPEAKER_BACK_LEFT | SPEAKER_BACK_RIGHT,
    SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT | SPEAKER_FRONT_CENTER | SPEAKER_BACK_LEFT | SPEAKER_BACK_RIGHT,
    SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT | SPEAKER_FRONT_CENTER | SPEAKER_LOW_FREQUENCY | SPEAKER_BACK_LEFT | SPEAKER_BACK_RIGHT
  };

  if(iChannels > 0 && iChannels < 7)
	m_wfxex.dwChannelMask = dwMask[iChannels-1];
  else
	m_wfxex.dwChannelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;  

  if (m_pXAudio2->CreateSourceVoice(&m_pSourceVoice,(WAVEFORMATEX*)&m_wfxex, NULL, 1.0f, this) != S_OK)
  {
    CLog::Log(LOGERROR, "*WARNING* Unable to create Voice stream!");
  }

  // XphysicalAlloc has page (4k) granularity, so allocate all the buffers in one chunk to avoid wasting 3k per buffer
  m_pbSampleData[0] = (BYTE*)XPhysicalAlloc(m_dwPacketSize * m_dwNumPackets, MAXULONG_PTR, 0, PAGE_READWRITE | PAGE_WRITECOMBINE);
  for (DWORD dwX = 1; dwX < m_dwNumPackets ; dwX++)
    m_pbSampleData[dwX] = m_pbSampleData[dwX - 1] + m_dwPacketSize;

  const CApplicationComponents &components = CServiceBroker::GetAppComponents();
  const boost::shared_ptr<const CApplicationVolumeHandling> appVolume = components.GetComponent<CApplicationVolumeHandling>();

  // set volume (from settings)
  m_nCurrentVolume = CXAudio2Sound::ConvertVolumeToDSVolume(appVolume->GetVolumeRatio());
  m_pSourceVoice->SetVolume( m_nCurrentVolume );

  m_bIsAllocated = true;
  if (m_pCallback)
  {
    m_pCallback->OnInitialize(iChannels, m_uiSamplesPerSec, m_uiBitsPerSample);
    m_VisBuffer = (PBYTE)malloc(m_VisMaxBytes = iChannels * m_uiSamplesPerSec * (m_uiBitsPerSample / 8) / 20);
  }
  else
    m_VisBuffer = 0;
  m_VisBytes = 0;
}

//***********************************************************************************************
CXAudio2Sound::~CXAudio2Sound()
{
  OutputDebugString("CXAudio2Sound2() dtor\n");
  Deinitialize();
}


//***********************************************************************************************
HRESULT CXAudio2Sound::Deinitialize()
{
  OutputDebugString("CXAudio2Sound2::Deinitialize\n");

  if(m_pSourceVoice)
  {
	m_pSourceVoice->Stop();
	m_pSourceVoice->FlushSourceBuffers();

	// Wait for all OnBufferEnd callbacks to complete before destroying.
	// FlushSourceBuffers is async on Xbox 360 - callbacks fire on the
	// audio thread and must finish their free() calls before we
	// destroy the voice and delete the critical section they use.
	XAUDIO2_VOICE_STATE state;
	do {
		m_pSourceVoice->GetState(&state);
	} while (state.BuffersQueued > 0);

	m_pSourceVoice->DestroyVoice();
  }

  if (m_VisBuffer)
	free(m_VisBuffer);
	
  m_VisBuffer = NULL;

  m_pXAudio2 = NULL;
  m_pSourceVoice = NULL;
  m_bInitialized = false;

  DeleteCriticalSection(&m_CriticalSection);

  return S_OK;
}


//***********************************************************************************************
HRESULT CXAudio2Sound::Pause()
{
  if (m_bPause) return S_OK;
  if (!m_pSourceVoice) return S_FALSE;
  CLog::Log(LOGDEBUG,"Pause stream");
  m_bPause = true;
  // Just stop the voice — do NOT flush source buffers.
  // Queued audio data stays in the pipeline and will resume
  // from where it left off, matching original DirectSound
  // behavior and preserving the correct GetDelay() value.
  m_pSourceVoice->Stop();
  
  return S_OK;
}

//***********************************************************************************************
HRESULT CXAudio2Sound::Resume()
{
  if (!m_bPause) return S_OK;
  if(!m_pSourceVoice) return S_FALSE;
  m_bPause = false;
  m_pSourceVoice->Start();

  // No counter reset needed — Pause() did not flush buffers,
  // so m_totalBytesSubmitted and m_samplesAtReset are still
  // valid and SamplesPlayed continues from where it froze.

  return S_OK;
}

//***********************************************************************************************
HRESULT CXAudio2Sound::Stop()
{
  buffered_bytes = 0;
  if (m_bPause) return S_OK;
  if(!m_pSourceVoice) return S_FALSE;

  // Check the status of each packet
  //mp_msg(0,0,"CASyncDirectSound::Stop");
  CLog::Log(LOGDEBUG,"Stop stream");
  m_bPaused = true;
  m_pSourceVoice->Stop();
  m_pSourceVoice->FlushSourceBuffers();

  m_totalBytesSubmitted = 0;
  {
	XAUDIO2_VOICE_STATE state;
	m_pSourceVoice->GetState(&state);
	m_samplesAtReset = state.SamplesPlayed;
  }
  m_VisBytes = 0;
  m_LastPacketCompletedAt.QuadPart=0;

  m_bFirstPackets = true;
  return S_OK;
}

//***********************************************************************************************
LONG CXAudio2Sound::GetCurrentVolume() const
{
  return m_nCurrentVolume;
}

//***********************************************************************************************
void CXAudio2Sound::Mute(bool bMute)
{
  if (bMute)
    m_pStream->SetVolume(GetMinimumVolume());
  else
    m_pStream->SetVolume(m_nCurrentVolume);
}

//***********************************************************************************************
HRESULT CXAudio2Sound::SetCurrentVolume(float volume)
{
  if (!m_bIsAllocated) return -1;
  m_nCurrentVolume = CXAudio2Sound::ConvertVolumeToDSVolume(volume);
  return m_pStream->SetVolume( m_nCurrentVolume );
}

//***********************************************************************************************
bool CXAudio2Sound::FindFreePacket( DWORD &dwIndex )
{
  if (!m_bIsAllocated) return false;

  // Check the status of each packet
  for ( DWORD i = 0; i < m_dwNumPackets; i++ )
  {
    // If we find a non-pending packet, return it
    if ( m_adwStatus[ i ] != XMEDIAPACKET_STATUS_PENDING)
    {
      dwIndex = i;
      return true;
    }
  }
  return false;
}

//***********************************************************************************************
DWORD CXAudio2Sound::GetSpace()
{
  if(!m_bInitialized || !m_pSourceVoice)
	return 0;

  XAUDIO2_VOICE_STATE state;
  m_pSourceVoice->GetState(&state);

  return MAX_BUFFERS - state.BuffersQueued;
}

//***********************************************************************************************
DWORD CXAudio2Sound::AddPackets(unsigned char *data, DWORD len)
{
  DWORD dwIndex = 0;
  DWORD iBytesCopied = 0;

  if(m_bPause || GetSpace() == 0 || len == 0)
	return 0;

  while (len >= m_dwPacketSize)
  {
    if ( FindFreePacket(dwIndex) )
      break;

	EnterCriticalSection(&m_CriticalSection);

	XAUDIO2_BUFFER SoundBuffer;

	SSoundData* pSoundData = NULL;
	pSoundData = new SSoundData;

	BYTE* pSnd = (BYTE*)malloc(len * sizeof(BYTE));
	memcpy(pSnd, data, len * sizeof(BYTE));
		
	memset(&SoundBuffer,0,sizeof(XAUDIO2_BUFFER));

	pSoundData->iSize = len;
	pSoundData->pVoid = (VOID*)pSnd;
	pSoundData->iStream = m_streamIndex;
	
	SoundBuffer.AudioBytes = len;
	SoundBuffer.pAudioData = pSnd;
	SoundBuffer.Flags = 0;  // Do NOT set XAUDIO2_END_OF_STREAM on every buffer
	SoundBuffer.pContext = (VOID*)pSoundData;

	m_pSourceVoice->SubmitSourceBuffer(&SoundBuffer);
	
	if(!m_bPause/* && !(status & DSBSTATUS_PLAYING)*/)
		m_pSourceVoice->Start(0);

	LeaveCriticalSection(&m_CriticalSection);
  }

#ifdef FADE_IN
  if (m_bFirstPackets)
  {
    if ( m_lFadeVolume < m_nCurrentVolume)
    {
      m_lFadeVolume += 200;
      m_pStream->SetVolume( m_lFadeVolume + DSBVOLUME_MIN);
    }
    else
    {
      m_pStream->SetVolume( m_nCurrentVolume + DSBVOLUME_MIN);
      m_bFirstPackets = false;
    }
  }
#endif
  return iBytesCopied;
}

FLOAT CXAudio2Sound::GetCacheTime()
{
  // calculate delay in buffer
  return (FLOAT)buffered_bytes / (FLOAT)(m_uiChannels * m_uiSamplesPerSec * (m_uiBitsPerSample>>3));
}

FLOAT CXAudio2Sound::GetCacheTotal()
{
  return (FLOAT)(m_dwPacketSize * m_dwNumPackets) / (FLOAT)(m_uiChannels * m_uiSamplesPerSec * (m_uiBitsPerSample>>3));
}

//***********************************************************************************************
FLOAT CXAudio2Sound::GetDelay()
{
	if (!m_bInitialized || !m_pSourceVoice)
		return 0.0f;

	// Query the hardware for the exact number of samples played.
	// This is drift-free unlike the previous wall-clock estimation.
	XAUDIO2_VOICE_STATE state;
	m_pSourceVoice->GetState(&state);

	DWORD bytesPerSample = (m_uiBitsPerSample >> 3) * m_uiChannels;

	// Guard against unsigned underflow: SamplesPlayed may be less than
	// m_samplesAtReset if the counter was reset by a Stop/Start cycle.
	UINT64 samplesSinceReset = 0;
	if (state.SamplesPlayed >= m_samplesAtReset)
		samplesSinceReset = state.SamplesPlayed - m_samplesAtReset;

	UINT64 bytesPlayed = samplesSinceReset * bytesPerSample;

	// Delay = bytes still in the pipeline waiting to be played
	INT64 bytesBuffered = (INT64)m_totalBytesSubmitted - (INT64)bytesPlayed;
	if (bytesBuffered < 0)
		bytesBuffered = 0;

	return (FLOAT)(m_SecondsPerByte * (DOUBLE)bytesBuffered);
}

//***********************************************************************************************
DWORD CXAudio2Sound::GetChunkLen()
{
  return m_dwPacketSize;
}
//***********************************************************************************************
int CXAudio2Sound::SetPlaySpeed(int iSpeed)
{
  return 0;
}

void CXAudio2Sound::RegisterAudioCallback(IAudioCallback *pCallback)
{
  if (!m_pCallback)
  {
    pCallback->OnInitialize(m_wfx.nChannels, m_wfx.nSamplesPerSec, m_wfx.wBitsPerSample );
    m_VisBuffer = (PBYTE)malloc(m_VisMaxBytes = m_wfx.nChannels * m_uiSamplesPerSec * (m_uiBitsPerSample / 8) / 20);
    m_VisBytes = 0;
  }
  m_pCallback = pCallback;
}

void CXAudio2Sound::UnRegisterAudioCallback()
{
  m_pCallback = NULL;
  free(m_VisBuffer);
  m_VisBuffer = NULL;
}

void CXAudio2Sound::WaitCompletion()
{
  if (!m_pSourceVoice)
	return;

  XAUDIO2_VOICE_STATE state;
  do {
	m_pSourceVoice->GetState(&state);
	if (state.BuffersQueued > 0)
	WaitForSingleObject(m_hBufferEndEvent, 100);
  } while (state.BuffersQueued > 0);
}

void CXAudio2Sound::SwitchChannels(int iAudioStream, bool bAudioOnAllSpeakers)
{
  (void)iAudioStream;
  (void)bAudioOnAllSpeakers;
  return;
}


void GetSigmoidCurve(float scale, short *curve)
{
  assert(scale > 1);
  // f(x) = a/(1 + e^{-bx}) + c

  // want it to map 0 .. 1, and have f'(0) = scale > 1
  // f(0) = a/2 + c = 0
  // f(1) = a/(1 + e^{-b}) + c = 1
  // f'(0) = -a/(1 + 1)^2.1.-b = ab/4 = scale
  // so a = 4scale/b
  // f(0) = 2scale/b + c = 0
  // f(1) = 4scale/b(1 + e^{-b}) + c = 1

  float b = 8/3*scale;   // reasonable approximation at least when k > 4
  for (int i = 0; i < 2000; i++)
  {
    // Newton-Raphson approximation
    float eb = exp(-b);
    float f = 4*scale/(b*(1 + eb)) - 2*scale/b - 1;
    float fp = -4*scale/(b*(1 + eb)*b*(1+eb))*(b*(1 - eb)+(1 + eb)) + 2*scale/(b*b);
    float b1 = b - f/fp;
    if (fabs(b1-b) < 1e-10)
      break;
    b = b1;
  }
  float a = 4*scale / b;
  float c = -a/2;

  // generate our mapping now
  for (float x = 0.0f; x <= 32767.0f; x++)
  {
    float y = a/(1 + exp(-b*(x/32767)))+c;
    *curve++ = (short)(y * 32767.0f + 0.5f);
  }
}

void GetCompressionCurve(float drc, short *curve)
{
  float powerdB = (90.0f - drc) / 90.0f;
  float scaledB = pow(32767.0f, 1 - powerdB);
  for (float in = 0; in <= 32767.0f; in++)
  {
    float out = pow(in, powerdB) * scaledB;
    *curve++ = (short)(out + 0.5f);
  }
}

void CXAudio2Sound::SetDynamicRangeCompression(long drc)
{
  if (m_drcAmount == drc)
    return;

  m_drcAmount = drc;

  // compute DRC table
  if (!m_drcTable && m_drcAmount)
    m_drcTable = new short[32768];

#define USE_SIGMOID

#ifdef USE_SIGMOID
  if (m_drcAmount)
  {
    float scaledB = pow(10.0f, m_drcAmount * 0.01f / 20);
    GetSigmoidCurve(scaledB, m_drcTable);
  }
  else
  { // no amplification, so reset to a linear scale
    for (int i = 0; i < 32768; i++)
      m_drcTable[i] = i;
  }
#else
  GetCompressionCurve(m_drcAmount*0.01f, m_drcTable);
#endif
}

void CXAudio2Sound::ApplyDynamicRangeCompression(void *dest, const void *source, const int bytes)
{
  if (!m_drcTable)
    return;
  const int shorts = bytes >> 1;
  short *input = (short *)source;
  short *output = (short *)dest;
  // now do the conversion
  for (int i = 0; i < shorts; i++)
  {
    short out = m_drcTable[abs(*input)];
    if (*input++ < 0) out = -out;
    *output++ = out;
  }
}
