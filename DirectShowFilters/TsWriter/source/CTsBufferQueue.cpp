
#include <windows.h>
#include "CTsBufferQueue.h"

CTsBufferQueue::CTsBufferQueue(void)
{
	m_Written = 0;
	m_Read = 0;
	m_Closed = false;
	m_Head = NULL;
	m_Tail = NULL;
}

CTsBufferQueue::~CTsBufferQueue()
{
	Close();
}

void CTsBufferQueue::Close(void)
{
	TsBufferQueueEntry* entry = m_Head;
	while (m_Head)
	{
		TsBufferQueueEntry* entryNext = m_Head->Next;
		delete m_Head;
		m_Head = entryNext;
	}

	m_Tail = NULL;
	m_Written = 0;
	m_Read = 0;
	m_Closed = true;
}

void CTsBufferQueue::Enque(byte* pPacket)
{
	if (m_Closed)
		return;

	int i = m_Written % TS_BUFFER_QUEUE_ENTRY_DATA_SIZE;
	if (i == 0)
	{
		//Segment boundary; new entry
		TsBufferQueueEntry* entry = new TsBufferQueueEntry();
		entry->Next = NULL;
		if (m_Head == NULL)
			m_Head = entry;
		else
			m_Tail->Next = entry;

		m_Tail = entry;
	}

	memcpy(m_Tail->Data + i, pPacket, TS_PACKET_LEN);
	m_Written += TS_PACKET_LEN;
}

byte* CTsBufferQueue::Deque(void)
{
	if (m_Closed || m_Read >= m_Written)
		return NULL;

	int i = m_Read % TS_BUFFER_QUEUE_ENTRY_DATA_SIZE;
	if (i == 0 && m_Read > 0)
	{
		//Segment boundary(except first); next entry
		TsBufferQueueEntry* entry = m_Head;
		m_Head = m_Head->Next;
		delete entry; //remove already readed segment
	}

	m_Read += TS_PACKET_LEN;
	return m_Head->Data + i;
}

int CTsBufferQueue::GetWritten(void)
{
	return m_Written;
}

int CTsBufferQueue::GetAvailable(void)
{
	return m_Written - m_Read;
}

bool CTsBufferQueue::GetClosed(void)
{
	return m_Closed;
}




