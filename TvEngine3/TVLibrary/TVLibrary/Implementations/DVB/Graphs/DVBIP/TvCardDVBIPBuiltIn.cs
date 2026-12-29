#region Copyright (C) 2005-2011 Team MediaPortal

// Copyright (C) 2005-2011 Team MediaPortal
// http://www.team-mediaportal.com
// 
// MediaPortal is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 2 of the License, or
// (at your option) any later version.
// 
// MediaPortal is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
// 
// You should have received a copy of the GNU General Public License
// along with MediaPortal. If not, see <http://www.gnu.org/licenses/>.

#endregion

using System;
using System.Runtime.InteropServices;
using DirectShowLib;
using TvLibrary.Interfaces;

namespace TvLibrary.Implementations.DVB
{
  /// <summary>
  /// DVB IP class
  /// </summary>
  public class TvCardDVBIPBuiltIn : TvCardDVBIP
  {
    private static int _IsMPIPTVLoadStreamImplemented = -1;

    /// <summary>
    /// Returns true if MPIPTVSource filter has IMPIPTVLoadStream interface implemented.
    /// </summary>
    public static bool IsMPIPTVLoadStreamImplemented
    {
      get
      {
        if (_IsMPIPTVLoadStreamImplemented < 0)
        {
          _IsMPIPTVLoadStreamImplemented = 0;

          //Check for IMPIPTVLoadStream in MPIPTVSource filter
          try
          {
            Type type = Type.GetTypeFromCLSID(typeof(MPIPTVSource).GUID);
            IBaseFilter filter = (IBaseFilter)Activator.CreateInstance(type);
            if (filter != null)
            {
              IntPtr pUnkn = Marshal.GetIUnknownForObject(filter);
              Guid guid = new Guid("31BFAD8C-A074-4A7F-A21C-0936246F4096"); //IMPIPTVLoadStream
              Marshal.QueryInterface(pUnkn, ref guid, out IntPtr pMpiptv);
              if (pMpiptv != IntPtr.Zero)
              {
                Marshal.Release(pMpiptv);
                _IsMPIPTVLoadStreamImplemented = 1;
                Log.Log.WriteFile("dvb: IMPIPTVLoadStream detected in MPIPTVSource filter.");
              }
              Marshal.Release(pUnkn);
              Marshal.ReleaseComObject(filter);
            }
          }
          catch (Exception ex)
          {
            Log.Log.Error("dvb: IsMPIPTVLoadStreamImplemented exception: {0}", ex.Message);
          }
        }
                
        return _IsMPIPTVLoadStreamImplemented == 1;
      }
    }

    /// <summary>
    /// Get registered IMPIPTVStreamHandler instance. Returns null if the MPIPTVSource filter doesn't implement IMPIPTVLoadStream interface or IMPIPTVStreamHandler isn't registered.
    /// </summary>
    public static IMPIPTVStreamHandler GetMPIPTVStreamHandler
    {
      get
      {
        if (IsMPIPTVLoadStreamImplemented && GlobalServiceProvider.Instance.IsRegistered<IMPIPTVStreamHandler>())
          return GlobalServiceProvider.Instance.Get<IMPIPTVStreamHandler>();

        return null;
      }
    }

    /// <summary>
    /// CLSID_MPIPTVSource
    /// </summary>
    [ComImport, Guid("D3DD4C59-D3A7-4b82-9727-7B9203EB67C0")]
    public class MPIPTVSource {}

    /// <summary>
    /// Constructor
    /// </summary>
    /// <param name="device"></param>
    /// <param name="sequence"></param>
    public TvCardDVBIPBuiltIn(DsDevice device, int sequence)
      : base(device, sequence)
    {
      _defaultUrl = "udp://@0.0.0.0:1234";
    }

    /// <summary>
    /// AddStreamSourceFilter
    /// </summary>
    /// <param name="url"></param>
    protected override void AddStreamSourceFilter(string url)
    {
      Log.Log.WriteFile("dvbip:Add MediaPortal IPTV Source Filter");
      _filterStreamSource = FilterGraphTools.AddFilterFromClsid(_graphBuilder, typeof (MPIPTVSource).GUID,
                                                                "MediaPortal IPTV Source Filter");
      AMMediaType mpeg2ProgramStream = new AMMediaType();
      mpeg2ProgramStream.majorType = MediaType.Stream;
      mpeg2ProgramStream.subType = MediaSubType.Mpeg2Transport;
      mpeg2ProgramStream.unkPtr = IntPtr.Zero;
      mpeg2ProgramStream.sampleSize = 0;
      mpeg2ProgramStream.temporalCompression = false;
      mpeg2ProgramStream.fixedSizeSamples = true;
      mpeg2ProgramStream.formatType = FormatType.None;
      mpeg2ProgramStream.formatSize = 0;
      mpeg2ProgramStream.formatPtr = IntPtr.Zero;

      bool bLoaded = false;
      if (IsMPIPTVLoadStreamImplemented)
      {
        IMPIPTVStreamHandler handler = GetMPIPTVStreamHandler;
        if (handler != null)
        {
          int iResult;
          try
          {
            iResult = handler.MPIPTVStreamCanOpen(url);
          }
          catch (Exception ex)
          {
            Log.Log.Error("dvb: error calling MPIPTVStreamCanOpen() in IMPIPTVStreamHandler: {0}", ex.Message);
            iResult = -1;
          }

          if (iResult < 0)
            Log.Log.WriteFile("dvb: IMPIPTVStreamHandler can't open '{0}' url.", url);
          else
          {
              Log.Log.WriteFile("dvb: using IMPIPTVLoadStream");
              ((IMPIPTVLoadStream)_filterStreamSource).Load(url, mpeg2ProgramStream, handler);
              bLoaded = true;
          }
        }
        else
          Log.Log.WriteFile("dvb: IMPIPTVStreamHandler not registered");
      }

      if (!bLoaded)
        ((IFileSourceFilter)_filterStreamSource).Load(url, mpeg2ProgramStream);

      //connect the [stream source] -> [inf tee]
      Log.Log.WriteFile("dvb:  Render [source]->[inftee]");
      int hr = _capBuilder.RenderStream(null, null, _filterStreamSource, null, _infTeeMain);
      if (hr != 0)
      {
        Log.Log.Error("dvb:Add source returns:0x{0:X}", hr);
        throw new TvException("Unable to add  source filter");
      }
    }

    /// <summary>
    /// RemoveStreamSourceFilter
    /// </summary>
    protected override void RemoveStreamSourceFilter()
    {
      if (_filterStreamSource != null)
      {
        _graphBuilder.RemoveFilter(_filterStreamSource);
        Release.ComObject("MediaPortal IPTV Source Filter", _filterStreamSource);
        _filterStreamSource = null;
      }
    }

    /// <summary>
    /// RunGraph
    /// </summary>
    /// <param name="subChannel"></param>
    /// <param name="url"></param>
    protected override void RunGraph(int subChannel, string url)
    {
      int hr;
      FilterState state;
      (_graphBuilder as IMediaControl).GetState(10, out state);
      if (state == FilterState.Running)
      {
        hr = (_graphBuilder as IMediaControl).StopWhenReady();
        if (hr < 0 || hr > 1)
        {
          Log.Log.WriteFile("dvb:  StopGraph returns: 0x{0:X}", hr);
          throw new TvException("Unable to stop graph");
        }
        if (_mapSubChannels.ContainsKey(subChannel))
        {
          _mapSubChannels[subChannel].OnGraphStopped();
        }
      }
      if (_mapSubChannels.ContainsKey(subChannel))
      {
        _mapSubChannels[subChannel].AfterTuneEvent -= new BaseSubChannel.OnAfterTuneDelegate(OnAfterTuneEvent);
        _mapSubChannels[subChannel].AfterTuneEvent += new BaseSubChannel.OnAfterTuneDelegate(OnAfterTuneEvent);
        _mapSubChannels[subChannel].OnGraphStart();
      }
      RemoveStreamSourceFilter();
      AddStreamSourceFilter(url);
      Log.Log.Info("dvb:  RunGraph");
      hr = (_graphBuilder as IMediaControl).Run();
      if (hr < 0 || hr > 1)
      {
        Log.Log.WriteFile("dvb:  RunGraph returns: 0x{0:X}", hr);
        throw new TvException("Unable to start graph");
      }
      //GetTunerSignalStatistics();
      _epgGrabbing = false;
      if (_mapSubChannels.ContainsKey(subChannel) && (url != _defaultUrl))
      {
        _mapSubChannels[subChannel].AfterTuneEvent -= new BaseSubChannel.OnAfterTuneDelegate(OnAfterTuneEvent);
        _mapSubChannels[subChannel].AfterTuneEvent += new BaseSubChannel.OnAfterTuneDelegate(OnAfterTuneEvent);
        _mapSubChannels[subChannel].OnGraphStarted();
      }
    }
  }
}