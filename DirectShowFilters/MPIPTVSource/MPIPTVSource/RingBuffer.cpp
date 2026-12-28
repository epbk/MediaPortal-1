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

#include "RingBuffer.h"

RingBuffer::RingBuffer(void)
{
	this->m_Buffer = NULL;
	this->DeleteBuffer();
}

RingBuffer::RingBuffer(unsigned int size)
{
	this->m_Buffer = NULL;
	this->DeleteBuffer();

	// create internal buffer
	this->InitializeBuffer(size);
}

RingBuffer::~RingBuffer(void)
{
	this->DeleteBuffer();
}

bool RingBuffer::InitializeBuffer(unsigned int size)
{
	// remove current buffer (if any)
	this->DeleteBuffer();

	this->m_Buffer = ALLOC_MEM(char, size);

	if (this->m_Buffer != NULL)
	{
		this->m_BufferSize = size;
		this->ClearBuffer();
	}

	return (this->m_Buffer != NULL);
}

void RingBuffer::ClearBuffer(void)
{
	this->m_PointRD = this->m_PointWR = this->m_BufferLevel = 0;
}

void RingBuffer::DeleteBuffer(void)
{
	FREE_MEM(this->m_Buffer);
	this->m_BufferSize = 0;
	this->ClearBuffer();
}

unsigned int RingBuffer::GetBufferSize()
{
	return this->m_BufferSize;
}

unsigned int RingBuffer::GetBufferFreeSpace()
{
	return this->m_BufferSize - this->m_BufferLevel;
}

unsigned int RingBuffer::GetBufferOccupiedSpace(void)
{
	return this->m_BufferLevel;
}

void RingBuffer::RemoveFromBuffer(unsigned int length)
{
	// the length to remove from buffer cannot be greater than occupied space
	length = min(length, this->m_BufferLevel);

	if (length > 0)
	{
		if (length == this->m_BufferLevel)
		{
			// removing all data from buffer
			this->ClearBuffer();
		}
		else
		{
			this->m_PointRD = (this->m_PointRD + length) % this->m_BufferSize;
			this->m_BufferLevel -= length;
		}
	}
}

unsigned int RingBuffer::AddToBuffer(char* source, unsigned int length)
{
	if (length > 0 && length <= (this->m_BufferSize - this->m_BufferLevel))
	{
		unsigned int iToEnd = this->m_BufferSize - this->m_PointWR;

		if (iToEnd >= length)
		{
			memcpy(this->m_Buffer + this->m_PointWR, source, length);
			this->m_PointWR = (this->m_PointWR + length) % this->m_BufferSize;
		}
		else
		{
			memcpy(this->m_Buffer + this->m_PointWR, source, iToEnd);
			this->m_PointWR = length - iToEnd;
			memcpy(this->m_Buffer, source + iToEnd, this->m_PointWR);
		}

		this->m_BufferLevel += length;

		return length;
	}

	return 0;
}

unsigned int RingBuffer::CopyFromBuffer(char* destination, unsigned int length, unsigned int packetSize)
{
	return this->CopyFromBuffer(destination, length, packetSize, 0);
}

unsigned int RingBuffer::CopyFromBuffer(char* destination, unsigned int length, unsigned int packetSize, unsigned int skip)
{
	unsigned int iToCopy = 0;

	// length cannot be greater than buffer occupied space
	length = this->m_BufferLevel > skip ? min(length, this->m_BufferLevel - skip) : 0;
	if (length > 0)
	{
		iToCopy = length;
		if (packetSize > 0)
			iToCopy -= length % packetSize;

		// copy to destination only if length is greater than zero
		if (iToCopy > 0)
		{
			unsigned int iFrom = (this->m_PointRD + skip) % this->m_BufferSize;
			unsigned int iToEnd = this->m_BufferSize - iFrom;

			if (iToEnd >= iToCopy)
				memcpy(destination, this->m_Buffer + iFrom, iToCopy);
			else
			{
				memcpy(destination, this->m_Buffer + iFrom, iToEnd);
				memcpy(destination + iToEnd, this->m_Buffer, (size_t)iToCopy - iToEnd);
			}
		}
	}

	return iToCopy;
}

unsigned int RingBuffer::GetFirstPosition(unsigned int start, char c)
{
	for (unsigned int i = start, iPos = this->m_PointRD; i < this->m_BufferLevel; i++, iPos++)
	{
		if (iPos == this->m_BufferSize)
			iPos = 0;

		if (this->m_Buffer[iPos] == c)
			return i;
	}

	return UINT_MAX;
}

bool RingBuffer::ResizeBuffer(unsigned int size)
{
	unsigned int iLevel = this->m_BufferLevel;
	bool result = size >= iLevel;
	if (result)
	{
		// requested buffer size is bigger than current occupied space
		// create new buffer
		char* bufferNew = ALLOC_MEM(char, size);
		result = bufferNew != NULL;

		if (result)
		{
			// copy content from current buffer to new buffer
			this->CopyFromBuffer(bufferNew, iLevel, 0);
			// delete current buffer
			this->DeleteBuffer();
			// set new buffer pointer
			this->m_Buffer = bufferNew;
			// set new start, end of buffer
			this->m_PointRD = 0;
			this->m_PointWR = this->m_BufferLevel = iLevel;
			this->m_BufferSize = size;
		}
	}

	return result;
}

bool RingBuffer::SafeResizeBuffer(HANDLE lockMutex, unsigned int size, bool logMessage, CLogger* logger, const TCHAR* protocolName, const TCHAR* functionName)
{
	bool result = false;
	if (lockMutex != NULL && size != this->m_BufferSize && ((logMessage && logger != NULL) || !logMessage))
	{
		WaitForSingleObject(lockMutex, INFINITE);
		result = this->ResizeBuffer(size);

		if (result && logMessage)
		{
			logger->Log(LOGGER_WARNING, _T("%s: %s: resized buffer, buffer size: %u, free buffer size: %u, occupied buffer size: %u"), 
				protocolName, functionName, this->m_BufferSize, this->GetBufferFreeSpace(), this->GetBufferOccupiedSpace());
		}
		ReleaseMutex(lockMutex);
	}

	return result;
}

void RingBuffer::Seek(unsigned int packetSize, char cSync, unsigned int length)
{
	if (packetSize > 0)
	{
		unsigned int start = 0;
		length = min(length, this->m_BufferLevel);
		while (start < length)
		{
			unsigned int tempStart = start;
			while (tempStart + packetSize < length && (this->m_Buffer[(this->m_PointRD + tempStart) % this->m_BufferSize] == cSync))
				tempStart += packetSize;

			if (length - tempStart <= packetSize)
				break;

			start++;
		}

		if (start > 0)
			this->RemoveFromBuffer(start);
	}
}