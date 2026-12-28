/*
    Copyright (C) 2007-2010 Team MediaPortal
    http://www.team-mediaportal.com

    This file is part of MediaPortal 2

    MediaPortal 2 is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    MediaPortal 2 is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with MediaPortal 2.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef __MPIPTV_STRM_DEFINE_DEFINED
#define __MPIPTV_STRM_DEFINE_DEFINED

#include "MPIPTV_STRM_Exports.h"
#include "Logger.h"
#include "ProtocolInterface.h"
#include "RingBuffer.h"
#include "MPIPTVSourceStream.h"

// we should get data in two seconds
#define STRM_RECEIVE_DATA_TIMEOUT_DEFAULT                   20000

#define STRM_OPEN_CONNECTION_MAXIMUM_ATTEMPTS_DEFAULT       3

#define CONFIGURATION_SECTION_FILE                          _T("STRM")

#define CONFIGURATION_STRM_RECEIVE_DATA_TIMEOUT             _T("StreamReceiveDataTimeout")
#define CONFIGURATION_STRM_OPEN_CONNECTION_MAXIMUM_ATTEMPTS _T("StreamOpenConnectionMaximumAttempts")

// returns protocol class instance
PIProtocol CreateProtocolInstance(void);

// destroys protocol class instance
void DestroyProtocolInstance(PIProtocol pProtocol);

// This class is exported from the MPIPTV_STRM.dll
class MPIPTV_STRM_API CMPIPTV_STRM : public IProtocol
{
public:
  // constructor
  // create instance of CMPITV_FILE class
  CMPIPTV_STRM(void);

  // destructor
  ~CMPIPTV_STRM(void);

  /* IProtocol interface */
  TCHAR *GetProtocolName(void);
  int Initialize(HANDLE lockMutex, CParameterCollection *configuration);
  int ClearSession(void);
  int ParseUrl(const TCHAR* url, const CParameterCollection* parameters, IMPIPTVStreamHandler* hnd);
  int OpenConnection(void);
  int IsConnected(void);
  void CloseConnection(void);
  void GetSafeBufferSizes(HANDLE lockMutex, unsigned int *freeSpace, unsigned int *occupiedSpace, unsigned int *bufferSize);
  void ReceiveData(bool *shouldExit);
  unsigned int FillBuffer(IMediaSample *pSamp, char *pData, long cbData);
  unsigned int GetReceiveDataTimeout(void);
  GUID GetInstanceId(void);
  unsigned int GetOpenConnectionMaximumAttempts(void);
  bool AllowConditionalAccessWaiting(void);

protected:
  CLogger logger;

  // holds file path
  LPWSTR filePath;
    
  IMPIPTVStreamHandler* m_IStreamHandler;
  
  HANDLE lockMutex;

  MPIPTVStream m_Stream;
    
  // holds various parameters supplied by TvService
  CParameterCollection *configurationParameters;
  // holds various parameters supplied by TvService when loading file
  CParameterCollection *loadParameters;
  
  // holds receive data timeout
  unsigned int receiveDataTimeout;
  
  // holds open connection maximum attempts
  unsigned int openConnetionMaximumAttempts;
    
  // specifies if input packets have to be dumped to file
  bool dumpInputPackets;
};

#endif
