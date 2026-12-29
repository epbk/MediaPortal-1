using System;
using System.Runtime.InteropServices;

namespace TvLibrary.Interfaces
{
  [Flags]
  public enum MPIPTVStreamStatusEnum
  {
    None = 0,
    Openned = 1,
    BufferActive = 2
  }

  [StructLayout(LayoutKind.Sequential)]
  public struct MPIPTVStream
  {
    /// <summary>
    /// MPIPTVSocketStatusEnum status flag bits.
    /// </summary>
    public uint Status;

    /// <summary>
    /// LPCWSTR string pointer to url to be openned. Set by owner of the MPIPTV socket.
    /// </summary>
    public IntPtr Url;

    /// <summary>
    /// Current buffer level in bytes. Set by remote client.
    /// </summary>
    public int BufferLevel;

    /// <summary>
    /// Current buffer size in bytes. Set by remote client.
    /// </summary>
    public int BufferSizeCurrent;

    /// <summary>
    /// Max buffer size in bytes. Set by remote client.
    /// </summary>
    public int BufferSizeMax;

    /// <summary>
    /// Mutex for synchronization to accessing 'Read' and 'Status' members. Set by owner of the MPIPTV socket.
    /// </summary>
    public IntPtr Mutex;

    /// <summary>
    /// Identifier. Set by remote client.
    /// </summary>
    public IntPtr Handle;

    /// <summary>
    /// Pointer to read method: int (__cdecl *Read)(void* bufferContext, char* buf, int buf_size, int timeout). Set by remote client.
    /// </summary>
    public IntPtr Read;

    /// <summary>
    /// Buffer pointer set by remote client. Must be passed in 'Read' method.
    /// </summary>
    public IntPtr BufferContext;
  };

  [ComVisible(true), ComImport, Guid("0564C0F9-73BD-45E2-8E94-00B832CBB4DE"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
  public interface IMPIPTVStreamHandler
  {
    /// <summary>
    /// Check if the handler can open the url.
    /// </summary>
    /// <param name="pszUrl">Url to be checked.</param>
    /// <returns>Returns 0 if the handler can open the url. Otherwise returns -1.</returns>
    [PreserveSig]
    int MPIPTVStreamCanOpen([In][MarshalAs(UnmanagedType.LPWStr)] string pszUrl);

    /// <summary>
    /// Open MPIPTV stream.
    /// </summary>
    /// <param name="pMPIPTVStream">Pointer to MPIPTV stream structure to be openned.</param>
    /// <param name="iTimeout"></param>
    /// <returns>Returns 0 if the handler sucesfully openned the MPIPTV stream. Otherwise returns -1.</returns>
    [PreserveSig]
    int MPIPTVStreamOpen(IntPtr pMPIPTVStream, int iTimeout);

    /// <summary>
    /// Close openned MPIPTV stream.
    /// </summary>
    /// <param name="pMPIPTVStream">Pointer to MPIPTV stream structure to be closed.</param>
    /// <returns>Returns 0 if the handler sucesfully closed the MPIPTV stream. Otherwise returns -1.</returns>
    [PreserveSig]
    int MPIPTVStreamClose(IntPtr pMPIPTVStream);
  }
}
