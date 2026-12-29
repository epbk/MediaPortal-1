#pragma once
#include <Windows.h>
#include "..\shared\PacketSync.h"

#define TS_BUFFER_QUEUE_ENTRY_DATA_SIZE (TS_PACKET_LEN * 348) //cca 64k

typedef struct TsBufferQueueEntry
{
	struct TsBufferQueueEntry* Next;
	byte Data[TS_BUFFER_QUEUE_ENTRY_DATA_SIZE];
} TsBufferQueueEntry;

class CTsBufferQueue
{
public:
	CTsBufferQueue(void);
	~CTsBufferQueue(void);

	int GetAvailable(void);
	int GetWritten(void);
	bool GetClosed(void);

	void Close(void);
	void Enque(byte* pPacket);
	byte* CTsBufferQueue::Deque(void);

private:
	int m_Written;
	int m_Read;
	bool m_Closed;
	TsBufferQueueEntry* m_Head;
	TsBufferQueueEntry* m_Tail;

};
