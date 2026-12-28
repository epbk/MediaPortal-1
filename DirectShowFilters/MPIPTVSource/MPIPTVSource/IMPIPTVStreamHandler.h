/*
    Copyright (C) 2007-2026 Team MediaPortal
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

#pragma once

#ifndef __IMPIPTVSTREAMHANDLER_DEFINED
#define __IMPIPTVSTREAMHANDLER_DEFINED

#define	FLAG_MPIPTV_STREAM_OPENNED (1 << 0) //Indicates sucesfully openned MPIPTV stream
#define	FLAG_MPIPTV_STREAM_BUFFER_ACTIVE (1 << 1) //Indicates valid both 'Read' access and buffer status in remote client.
#define	FLAG_MPIPTV_STREAM_OPENNED_AND_ACTIVE (FLAG_MPIPTV_STREAM_OPENNED | FLAG_MPIPTV_STREAM_BUFFER_ACTIVE) //Indicates sucesfully openned and active MPIPTV stream

struct MPIPTVStream
{
    /// <summary>
    /// Status flag bits. Controlled by remote client. Access must be synchronized by 'Mutex' member.
    /// </summary>
    unsigned int Status;

    /// <summary>
    /// LPCWSTR string pointer to url to be openned. Set by owner of the MPIPTV stream.
    /// </summary>
    LPCWSTR Url;

	/// <summary>
	/// Current buffer level in bytes. Set by remote client. The FLAG_MPIPTV_STREAM_BUFFER_ACTIVE flag in Status must be controlled by remote client to indicate valid access. Access must be synchronized by 'Mutex' member.
	/// </summary>
	int BufferLevel;

	/// <summary>
	/// Current buffer size in bytes. Set by remote client. The FLAG_MPIPTV_STREAM_BUFFER_ACTIVE flag in Status must be controlled by remote client to indicate valid access. Access must be synchronized by 'Mutex' member.
	/// </summary>
	int BufferSizeCurrent;

	/// <summary>
	/// Max buffer size in bytes. Set by remote client. The FLAG_MPIPTV_STREAM_BUFFER_ACTIVE flag in Status must be controlled by remote client to indicate valid access. Access must be synchronized by 'Mutex' member.
	/// </summary>
	int BufferSizeMax;

    /// <summary>
    /// Mutex for synchronization to accessing 'Read' and 'Status' members. Set by owner of the MPIPTV stream.
    /// </summary>
    HANDLE Mutex;

    /// <summary>
    /// Identifier. Set by remote client.
    /// </summary>
    HANDLE Handle;

    /// <summary>
    /// Pointer to read method. Set by remote client. The FLAG_MPIPTV_SOCKET_BUFFER_ACTIVE flag in Status must be controlled by remote client to indicate valid access. Access must be synchronized by 'Mutex' member.
    /// Arguments: 'bufferContext' is 'BufferContext' value of this MPIPTV stream; 'buf' is pointer to byte data buffer to be filled by remote client; 'buf_size' is length of 'buf' data buffer; timeout is max time to wait in ms (0 == no wait).
    /// </summary>
    int (__cdecl *Read)(void* bufferContext, char* buf, int buf_size, int timeout);

    /// <summary>
    /// Buffer pointer set by remote client. Must be passed in 'Read' method.
    /// </summary>
    void* BufferContext;
};

DEFINE_GUID(IID_IMPIPTVStreamHandler, 0x564c0f9, 0x73bd, 0x45e2, 0x8e, 0x94, 0x0, 0xb8, 0x32, 0xcb, 0xb4, 0xde);

MIDL_INTERFACE("0564C0F9-73BD-45E2-8E94-00B832CBB4DE")
IMPIPTVStreamHandler : public IUnknown
{
public:

    virtual HRESULT STDMETHODCALLTYPE MPIPTVStreamCanOpen(LPCWSTR pszUrl) = 0;
    virtual HRESULT STDMETHODCALLTYPE MPIPTVStreamOpen(MPIPTVStream* pStream, int iTimeout) = 0;
    virtual HRESULT STDMETHODCALLTYPE MPIPTVStreamClose(MPIPTVStream* pStream) = 0;
};


#endif
