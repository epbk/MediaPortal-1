/*
 *	Copyright (C) 2006-2010 Team MediaPortal
 *	http://www.team-mediaportal.com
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
 *  along with GNU Make; see the file COPYING.  If not, write to
 *  the Free Software Foundation, 675 Mass Ave, Cambridge, MA 02139, USA.
 *  http://www.gnu.org/copyleft/gpl.html
 *
 */
#pragma once
#include "sectiondecoder.h"
#include "PidTable.h"
#include "tsheader.h"
#include "pidtable.h"
#include <map>
#include <vector>
using namespace std;

#define SERVICE_TYPE_VIDEO_UNKNOWN	-1
#define SERVICE_TYPE_VIDEO_MPEG1		0x1
#define SERVICE_TYPE_VIDEO_MPEG2		0x2
#define SERVICE_TYPE_VIDEO_MPEG2_DCII	0x80
#define SERVICE_TYPE_DCII_OR_LPCM		0x80 // can be DC-II MPEG2 Video OR LPCM Audio if registration descriptor=HDMV
#define SERVICE_TYPE_VIDEO_MPEG4		0x10
#define SERVICE_TYPE_VIDEO_H264		  0x1b
#define SERVICE_TYPE_VIDEO_HEVC     0x24

#define SERVICE_TYPE_AUDIO_UNKNOWN	-1
#define SERVICE_TYPE_AUDIO_MPEG1		0x3
#define SERVICE_TYPE_AUDIO_MPEG2		0x4
#define SERVICE_TYPE_AUDIO_AC3			0x81 //fake
#define SERVICE_TYPE_AUDIO_E_AC3		0x87 //fake
#define SERVICE_TYPE_AUDIO_DD_PLUS  0x84 
#define SERVICE_TYPE_AUDIO_AAC			0x0f
#define SERVICE_TYPE_AUDIO_LATM_AAC	0x11 //LATM AAC audio

//#define SERVICE_TYPE_AUDIO_ATSC_EAC3 0x87 //ATSC A/52

#define SERVICE_TYPE_PRIVATE_SECTION	0x5 //privately defined
#define SERVICE_TYPE_PRIVATE_DATA	0x6 // privately defined (i.e., DVB subtitles/VBI ,AC-3, AC-4)

#define SERVICE_TYPE_MPEGH		0x2d

#define DESCRIPTOR_REGISTRATION     0x05
#define DESCRIPTOR_DVB_AC3				  0x6a
#define DESCRIPTOR_DVB_E_AC3			  0x7a
#define DESCRIPTOR_VBI_TELETEXT     0x46
#define DESCRIPTOR_DVB_TELETEXT			0x56
#define DESCRIPTOR_DVB_SUBTITLING		0x59
#define DESCRIPTOR_MPEG_ISO639_Lang		0x0a
#define DESCRIPTOR_STREAM_IDENTIFIER	0x52

#define DESCRIPTOR_MPEGH			0x3f

#define MPEGH_EXTENSION_DESCRIPTOR_3D_AUDIO					0x08
#define MPEGH_EXTENSION_DESCRIPTOR_3D_AUDIO_CONFIG			0x09
#define MPEGH_EXTENSION_DESCRIPTOR_3D_AUDIO_SCENE			0x0A
#define MPEGH_EXTENSION_DESCRIPTOR_3D_AUDIO_TEXT_LABEL		0x0B
#define MPEGH_EXTENSION_DESCRIPTOR_3D_AUDIO_MULTI_STREAM	0x0C
#define MPEGH_EXTENSION_DESCRIPTOR_3D_AUDIO_DRC_LOUDNESS	0x0D
#define MPEGH_EXTENSION_DESCRIPTOR_3D_AUDIO_COMMAND			0x0E


#define DESCRIPTOR_REGISTRATION_AC4 0x41432D34
#define DESCRIPTOR_REGISTRATION_HDMV 0x48444D56


/*---------------------------------------------------------------------------------------
CBasePmtParser is the base class for both TsReader+TsWriter PMT parsing classes.
Some specific functions like callback handling have to be implemented in derived classes.
----------------------------------------------------------------------------------------- */
class CBasePmtParser: public  CSectionDecoder
{
public:
  CBasePmtParser(void);
  virtual ~CBasePmtParser(void);
	void    OnTsPacket(byte* tsPacket);
	void		OnNewSection(CSection& sections);
  virtual void    PmtFoundCallback(); // implement in derived classes.
  virtual void    PidsFoundCallback();// implement in derived classes.
	void	  Reset();
  bool    IsReady();
	void		SetFilter(int pid,int serviceId);
	void		GetFilter(int &pid,int &serviceId);
  bool    DecodePmtPidTable(CSection& section);
  CPidTable&  GetPidInfo();
protected:
  int				m_pmtPid;
	int				m_serviceId;
	bool			m_isFound;
  CTsHeader m_tsHeader;
  CPidTable m_pidInfo;  
};
