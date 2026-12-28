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

#include "stdafx.h"

#include "MPIPTV_STRM.h"
#include "Network.h"
#include "Utilities.h"

#include <WinInet.h>
#include <stdio.h>

// protocol implementation name
#define PROTOCOL_IMPLEMENTATION_NAME                                    _T("CMPIPTV_STRM")

PIProtocol CreateProtocolInstance(void)
{
	return new CMPIPTV_STRM;
}

void DestroyProtocolInstance(PIProtocol pProtocol)
{
	if (pProtocol != NULL)
	{
		CMPIPTV_STRM* pClass = (CMPIPTV_STRM*)pProtocol;
		delete pClass;
	}
}

CMPIPTV_STRM::CMPIPTV_STRM()
{
	this->logger.Log(LOGGER_INFO, METHOD_START_FORMAT, PROTOCOL_IMPLEMENTATION_NAME, METHOD_CONSTRUCTOR_NAME);

	this->lockMutex = NULL;

	this->filePath = NULL;
	this->m_IStreamHandler = NULL;

	this->configurationParameters = new CParameterCollection();
	this->loadParameters = new CParameterCollection();
	this->receiveDataTimeout = 0;
	this->openConnetionMaximumAttempts = STRM_OPEN_CONNECTION_MAXIMUM_ATTEMPTS_DEFAULT;

	this->dumpInputPackets = false;

	memset(&this->m_Stream, 0, sizeof(MPIPTVStream));

	this->logger.Log(LOGGER_INFO, METHOD_END_FORMAT, PROTOCOL_IMPLEMENTATION_NAME, METHOD_CONSTRUCTOR_NAME);
}

CMPIPTV_STRM::~CMPIPTV_STRM()
{
	this->logger.Log(LOGGER_INFO, METHOD_START_FORMAT, PROTOCOL_IMPLEMENTATION_NAME, METHOD_DESTRUCTOR_NAME);

	if (this->IsConnected())
		this->CloseConnection();

	delete this->configurationParameters;
	delete this->loadParameters;

	FREE_MEM(this->filePath);

	this->logger.Log(LOGGER_INFO, METHOD_END_FORMAT, PROTOCOL_IMPLEMENTATION_NAME, METHOD_DESTRUCTOR_NAME);
}

int CMPIPTV_STRM::ClearSession(void)
{
	this->logger.Log(LOGGER_INFO, METHOD_START_FORMAT, PROTOCOL_IMPLEMENTATION_NAME, METHOD_CLEAR_SESSION_NAME);

	if (this->IsConnected())
		this->CloseConnection();

	this->loadParameters->Clear();
	this->logger.Log(LOGGER_INFO, METHOD_END_FORMAT, PROTOCOL_IMPLEMENTATION_NAME, METHOD_CLEAR_SESSION_NAME);

	return STATUS_OK;
}

int CMPIPTV_STRM::Initialize(HANDLE lockMutex, CParameterCollection* configuration)
{
	this->configurationParameters->Clear();
	if (configuration != NULL)
	{
		this->configurationParameters->Append(configuration);
	}
	this->configurationParameters->LogCollection(&this->logger, LOGGER_VERBOSE, PROTOCOL_IMPLEMENTATION_NAME, METHOD_INITIALIZE_NAME);

	long iptvBufferSize = this->configurationParameters->GetValueLong(CONFIGURATION_IPTV_BUFFER_SIZE, true, IPTV_BUFFER_SIZE_DEFAULT);
	this->receiveDataTimeout = this->configurationParameters->GetValueLong(CONFIGURATION_STRM_RECEIVE_DATA_TIMEOUT, true, STRM_RECEIVE_DATA_TIMEOUT_DEFAULT);
	this->openConnetionMaximumAttempts = this->configurationParameters->GetValueLong(CONFIGURATION_STRM_OPEN_CONNECTION_MAXIMUM_ATTEMPTS, true, STRM_OPEN_CONNECTION_MAXIMUM_ATTEMPTS_DEFAULT);
	this->dumpInputPackets = this->configurationParameters->GetValueBool(CONFIGURATION_DUMP_INPUT_PACKETS, true, DUMP_INPUT_PACKETS_DEFAULT);

	this->receiveDataTimeout = (this->receiveDataTimeout < 0) ? STRM_RECEIVE_DATA_TIMEOUT_DEFAULT : this->receiveDataTimeout;
	this->openConnetionMaximumAttempts = (this->openConnetionMaximumAttempts < 0) ? STRM_OPEN_CONNECTION_MAXIMUM_ATTEMPTS_DEFAULT : this->openConnetionMaximumAttempts;

	this->lockMutex = lockMutex;
	if (this->lockMutex == NULL)
		return STATUS_ERROR;

	this->m_Stream.Mutex = lockMutex;


	return STATUS_OK;
}

TCHAR* CMPIPTV_STRM::GetProtocolName(void)
{
	return Duplicate(CONFIGURATION_SECTION_FILE);
}

int CMPIPTV_STRM::ParseUrl(const TCHAR* url, const CParameterCollection* parameters, IMPIPTVStreamHandler* hnd)
{
	int result = STATUS_OK;
	this->logger.Log(LOGGER_INFO, METHOD_START_FORMAT, PROTOCOL_IMPLEMENTATION_NAME, METHOD_PARSE_URL_NAME);

	this->ClearSession();
	this->loadParameters->Append((CParameterCollection*)parameters);
	this->loadParameters->LogCollection(&this->logger, LOGGER_VERBOSE, PROTOCOL_IMPLEMENTATION_NAME, METHOD_PARSE_URL_NAME);

	if (hnd == NULL)
	{
		this->logger.Log(LOGGER_INFO, METHOD_MESSAGE_FORMAT, PROTOCOL_IMPLEMENTATION_NAME, METHOD_PARSE_URL_NAME, _T("unsupported protocol: IStreamHandler is NULL'"));
		return STATUS_ERROR;
	}

	this->m_IStreamHandler = hnd;

	ALLOC_MEM_DEFINE_SET(urlComponents, URL_COMPONENTS, 1, 0);
	if (urlComponents == NULL)
	{
		this->logger.Log(LOGGER_ERROR, METHOD_MESSAGE_FORMAT, PROTOCOL_IMPLEMENTATION_NAME, METHOD_PARSE_URL_NAME, _T("cannot allocate memory for 'url components'"));
		result = STATUS_ERROR;
	}

	if (result == STATUS_OK)
	{
		ZeroURL(urlComponents);
		urlComponents->dwStructSize = sizeof(URL_COMPONENTS);

		this->logger.Log(LOGGER_INFO, _T("%s: %s: url: %s"), PROTOCOL_IMPLEMENTATION_NAME, METHOD_PARSE_URL_NAME, url);

		if (!InternetCrackUrl(url, 0, 0, urlComponents))
		{
			this->logger.Log(LOGGER_ERROR, _T("%s: %s: InternetCrackUrl() error: %u"), PROTOCOL_IMPLEMENTATION_NAME, METHOD_PARSE_URL_NAME, GetLastError());
			result = STATUS_ERROR;
		}
	}

	if (result == STATUS_OK)
	{
		int length = urlComponents->dwSchemeLength + 1;
		ALLOC_MEM_DEFINE_SET(protocol, TCHAR, length, 0);
		if (protocol == NULL)
		{
			this->logger.Log(LOGGER_ERROR, METHOD_MESSAGE_FORMAT, PROTOCOL_IMPLEMENTATION_NAME, METHOD_PARSE_URL_NAME, _T("cannot allocate memory for 'protocol'"));
			result = STATUS_ERROR;
		}

		if (result == STATUS_OK)
		{
			_tcsncat_s(protocol, length, urlComponents->lpszScheme, urlComponents->dwSchemeLength);

			int i = MultiByteToWideChar(CP_ACP, 0, url, -1, NULL, 0);
			this->filePath = new wchar_t[i];
			if (this->filePath == NULL)
			{
				this->logger.Log(LOGGER_ERROR, METHOD_MESSAGE_FORMAT, PROTOCOL_IMPLEMENTATION_NAME, METHOD_PARSE_URL_NAME, _T("cannot allocate memory for 'filepath'"));
				result = STATUS_ERROR;
			}
			else
			{
				MultiByteToWideChar(CP_ACP, 0, url, -1, this->filePath, i);

				if (FAILED(hnd->MPIPTVStreamCanOpen(this->filePath)))
				{
					// not supported protocol
					this->logger.Log(LOGGER_INFO, _T("%s: %s: unsupported protocol '%s'"), PROTOCOL_IMPLEMENTATION_NAME, METHOD_PARSE_URL_NAME, protocol);
					result = STATUS_ERROR;
				}
				else
					this->m_Stream.Url = this->filePath;
			}
		}

		FREE_MEM(protocol);
	}

	FREE_MEM(urlComponents);

	this->logger.Log(LOGGER_INFO, (result == STATUS_OK) ? METHOD_END_FORMAT : METHOD_END_FAIL_FORMAT, PROTOCOL_IMPLEMENTATION_NAME, METHOD_PARSE_URL_NAME);

	return result;
}

int CMPIPTV_STRM::OpenConnection(void)
{
	int result = this->m_IStreamHandler != NULL && this->filePath != NULL ? STATUS_OK : STATUS_ERROR;
	this->logger.Log(LOGGER_INFO, METHOD_START_FORMAT, PROTOCOL_IMPLEMENTATION_NAME, METHOD_OPEN_CONNECTION_NAME);

	WaitForSingleObject(this->lockMutex, INFINITE);
	if (result == STATUS_OK && this->m_Stream.Status == 0)
	{
		if (FAILED(this->m_IStreamHandler->MPIPTVStreamOpen(&this->m_Stream, this->receiveDataTimeout)) || !this->IsConnected())
		{
			this->logger.Log(LOGGER_ERROR, _T("%s: %s: error occured while opening stream, error: %i"), PROTOCOL_IMPLEMENTATION_NAME, METHOD_OPEN_CONNECTION_NAME, errno);
			result = STATUS_ERROR;
		}
	}
	ReleaseMutex(this->lockMutex);
	this->logger.Log(LOGGER_INFO, (result == STATUS_OK) ? METHOD_END_FORMAT : METHOD_END_FAIL_FORMAT, PROTOCOL_IMPLEMENTATION_NAME, METHOD_OPEN_CONNECTION_NAME);
	return result;
}

int CMPIPTV_STRM::IsConnected(void)
{
	return (this->m_Stream.Status & FLAG_MPIPTV_STREAM_OPENNED) != 0;
}

void CMPIPTV_STRM::CloseConnection(void)
{
	this->logger.Log(LOGGER_INFO, METHOD_START_FORMAT, PROTOCOL_IMPLEMENTATION_NAME, METHOD_CLOSE_CONNECTION_NAME);

	if (this->IsConnected())
	{
		this->logger.Log(LOGGER_INFO, _T("%s: %s: connection: %lli"), PROTOCOL_IMPLEMENTATION_NAME, METHOD_CLOSE_CONNECTION_NAME, this->m_Stream.Handle);
		this->m_IStreamHandler->MPIPTVStreamClose(&this->m_Stream);
	}

	this->m_Stream.Handle = NULL;
	this->m_Stream.Status = 0;

	this->logger.Log(LOGGER_INFO, METHOD_END_FORMAT, PROTOCOL_IMPLEMENTATION_NAME, METHOD_CLOSE_CONNECTION_NAME);
}

void CMPIPTV_STRM::GetSafeBufferSizes(HANDLE lockMutex, unsigned int* freeSpace, unsigned int* occupiedSpace, unsigned int* bufferSize)
{
	WaitForSingleObject(lockMutex, INFINITE);
	if (freeSpace != NULL)
	{
		*freeSpace = 0;
	}
	if (occupiedSpace != NULL)
	{
		*occupiedSpace = (this->m_Stream.Status & FLAG_MPIPTV_STREAM_OPENNED_AND_ACTIVE) == FLAG_MPIPTV_STREAM_OPENNED_AND_ACTIVE
			? this->m_Stream.BufferLevel : 0;
	}
	if (bufferSize != NULL)
	{
		*bufferSize = 0;
	}
	ReleaseMutex(lockMutex);
}

void CMPIPTV_STRM::ReceiveData(bool* shouldExit)
{
	//if (!this->IsConnected())
	//{
	//	this->logger.Log(LOGGER_WARNING, _T("%s: %s: stream not opened, opening stream"), PROTOCOL_IMPLEMENTATION_NAME, METHOD_RECEIVE_DATA_NAME);
	//	// re-open connection if previous is lost
	//	if (this->OpenConnection() != STATUS_OK)
	//		this->CloseConnection();
	//}
}

unsigned int CMPIPTV_STRM::FillBuffer(IMediaSample* pSamp, char* pData, long cbData)
{
	int iResult = 0;//, iRD;

	//TS packet size allign
	cbData -= (cbData % DVB_PACKET_SIZE);

	WaitForSingleObject(this->lockMutex, INFINITE);

	if ((this->m_Stream.Status & FLAG_MPIPTV_STREAM_OPENNED_AND_ACTIVE) != FLAG_MPIPTV_STREAM_OPENNED_AND_ACTIVE)
		iResult = 0;
	else
		iResult = this->m_Stream.Read(this->m_Stream.BufferContext, pData, cbData, 100);

	ReleaseMutex(this->lockMutex);

	/*
	while (iResult < cbData)
	{
		WaitForSingleObject(this->lockMutex, INFINITE);

		if ((this->m_Stream.Status & FLAG_MPIPTV_STREAM_OPENNED_AND_ACTIVE) != FLAG_MPIPTV_STREAM_OPENNED_AND_ACTIVE)
			break;

		iRD = this->m_Stream.Read(this->m_Stream.Buffer, pData + iResult, cbData - iResult);

		ReleaseMutex(this->lockMutex);

		if (iRD <= 0)
			break;

		iResult += iRD;

		//Check SYNC byte
		if (*pData != SYNC_BYTE)
		{
			int i = 1, iTmp;
			while (i < iResult)
			{
				iTmp = i;
				while ((iTmp + DVB_PACKET_SIZE) < iResult && pData[iTmp] == SYNC_BYTE)
					iTmp += DVB_PACKET_SIZE;

				if (iResult - iTmp <= DVB_PACKET_SIZE)
					break;

				i++;
			}

			this->logger.Log(LOGGER_DATA, _T("%s: %s: skipped data: %i"), PROTOCOL_IMPLEMENTATION_NAME, METHOD_FILL_BUFFER_NAME, i);

			if (i < iResult)
			{
				//Skip
				memcpy(pData, pData + i, i);
				iResult -= i;
			}
			else
				iResult = 0;
		}
	}
	*/

	if (iResult > 0)
	{
		pSamp->SetActualDataLength(iResult);

		if (this->dumpInputPackets)
			DumpInputPacket(this->GetInstanceId(), iResult, pData);
	}

	this->logger.Log(LOGGER_DATA, _T("%s: %s: posted data: %i"), PROTOCOL_IMPLEMENTATION_NAME, METHOD_FILL_BUFFER_NAME, iResult);

	return iResult;
}

unsigned int CMPIPTV_STRM::GetReceiveDataTimeout(void)
{
	return this->receiveDataTimeout;
}

GUID CMPIPTV_STRM::GetInstanceId(void)
{
	return this->logger.loggerInstance;
}

unsigned int CMPIPTV_STRM::GetOpenConnectionMaximumAttempts(void)
{
	return this->openConnetionMaximumAttempts;
}

bool CMPIPTV_STRM::AllowConditionalAccessWaiting(void)
{
	return false;
}
