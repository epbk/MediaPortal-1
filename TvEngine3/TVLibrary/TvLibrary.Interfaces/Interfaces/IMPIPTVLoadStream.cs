using System;
using DirectShowLib;
using System.Security;
using System.Runtime.InteropServices;

namespace TvLibrary.Interfaces
{
  [ComImport, SuppressUnmanagedCodeSecurity, Guid("31BFAD8C-A074-4A7F-A21C-0936246F4096"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
  public interface IMPIPTVLoadStream
  {
    [PreserveSig]
    int Load(
      [In, MarshalAs(UnmanagedType.LPWStr)] string pszFileName,
      [In, MarshalAs(UnmanagedType.LPStruct)] AMMediaType pmt,
      [In] IMPIPTVStreamHandler handler
      );
  }
}
