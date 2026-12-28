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

#ifndef __IMPIPTVLOADSTREAM_DEFINED
#define __IMPIPTVLOADSTREAM_DEFINED

#include "IMPIPTVStreamHandler.h"

DEFINE_GUID(IID_IMPIPTVLoadStream, 0x31bfad8c, 0xa074, 0x4a7f, 0xa2, 0x1c, 0x9, 0x36, 0x24, 0x6f, 0x40, 0x96);

// provides interface for specifying additional parameters
MIDL_INTERFACE("31BFAD8C-A074-4A7F-A21C-0936246F4096")
IMPIPTVLoadStream : public IUnknown
{
public:
    virtual STDMETHODIMP Load(LPCOLESTR pszFileName, const AM_MEDIA_TYPE* pmt, IMPIPTVStreamHandler* handler) = 0;
};


#endif
