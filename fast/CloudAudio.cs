using System;
using System.Runtime.InteropServices;
using System.Diagnostics;
using System.Collections.Generic;

// Core Audio fallback for players without a Windows media session.
internal static class CloudAudio {
    [ComImport, Guid("BCDE0395-E52F-467C-8E3D-C4579291692E")]
    class Devices {}
    [ComImport, InterfaceType(ComInterfaceType.InterfaceIsIUnknown), Guid("A95664D2-9614-4F35-A746-DE8DB63617E6")]
    interface Enumerator {
        void EnumAudioEndpoints(int flow, int mask, out Collection devices);
    }
    [ComImport, InterfaceType(ComInterfaceType.InterfaceIsIUnknown), Guid("0BD7A1BE-7A1A-44DB-8397-CC5392387B5E")]
    interface Collection {
        void GetCount(out uint count);
        void Item(uint index, out Device device);
    }
    [ComImport, InterfaceType(ComInterfaceType.InterfaceIsIUnknown), Guid("D666063F-1587-4E43-81F1-B948E807363F")]
    interface Device {
        void Activate(ref Guid id, int context, IntPtr param, [MarshalAs(UnmanagedType.IUnknown)] out object result);
    }
    [ComImport, InterfaceType(ComInterfaceType.InterfaceIsIUnknown), Guid("77AA99A0-1BD6-484F-8BC7-2C654C9A9B6F")]
    interface Manager {
        void GetAudioSessionControl();
        void GetSimpleAudioVolume();
        void GetSessionEnumerator(out Sessions sessions);
    }
    [ComImport, InterfaceType(ComInterfaceType.InterfaceIsIUnknown), Guid("E2F5BB11-0570-40CA-ACDD-3AA01277DEE8")]
    interface Sessions {
        void GetCount(out int count);
        void GetSession(int index, [MarshalAs(UnmanagedType.IUnknown)] out object session);
    }
    [ComImport, InterfaceType(ComInterfaceType.InterfaceIsIUnknown), Guid("BFB7FF88-7239-4FC9-8FA2-07C950BE9C6D")]
    interface Control {
        void GetState(out int state);
        void GetDisplayName();
        void SetDisplayName();
        void GetIconPath();
        void SetIconPath();
        void GetGroupingParam();
        void SetGroupingParam();
        void RegisterAudioSessionNotification();
        void UnregisterAudioSessionNotification();
        void GetSessionIdentifier();
        void GetSessionInstanceIdentifier();
        void GetProcessId(out int pid);
    }
    [ComImport, InterfaceType(ComInterfaceType.InterfaceIsIUnknown), Guid("C02216F6-8C67-4B5B-9D00-D008E73E0064")]
    interface Meter {
        void GetPeakValue(out float peak);
    }
    static bool HasSignal(object session) {
        var meter=session as Meter;
        if(meter==null) return false;
        for(int i=0;i<6;i++) {
            float peak;
            meter.GetPeakValue(out peak);
            if(peak>0.00001f) return true;
            System.Threading.Thread.Sleep(25);
        }
        return false;
    }
    static void Release(object o) {
        if(o!=null) Marshal.ReleaseComObject(o);
    }
    static void Active(Device device, HashSet<string> found) {
        object manager=null;
        Sessions sessions=null;
        try {
            Guid iid=typeof(Manager).GUID;
            device.Activate(ref iid,23,IntPtr.Zero,out manager);
            ((Manager)manager).GetSessionEnumerator(out sessions);
            int count;
            sessions.GetCount(out count);
            for(int i=0;i<count;i++) {
                object session=null;
                try {
                    sessions.GetSession(i,out session);
                    var control=(Control)session;
                    int state,pid;
                    control.GetState(out state);
                    if(state!=1) continue;
                    control.GetProcessId(out pid);
                    if(pid<=0) continue;
                    using(var process=Process.GetProcessById(pid)) {
                        string app=process.ProcessName.ToLowerInvariant();
                        switch(app) {
                            case "cloudmusic": case "哔哩哔哩": case "bilibili": case "bilibilipc":
                            case "msedge": case "chrome": case "firefox": case "brave": case "vivaldi":
                                if(!found.Contains(app) && HasSignal(session)) found.Add(app);
                                break;
                        }
                    }
                } catch(COMException) {} catch(ArgumentException) {} catch(InvalidOperationException) {}
                  catch(System.ComponentModel.Win32Exception) {}
                finally { Release(session); }
            }
        } finally { Release(sessions); Release(manager); }
    }
    public static HashSet<string> Playing() {
        var found=new HashSet<string>();
        var audio=(Enumerator)new Devices();
        Collection outputs=null;
        try {
            audio.EnumAudioEndpoints(0,1,out outputs);
            uint count;
            outputs.GetCount(out count);
            for(uint i=0;i<count;i++) {
                Device device=null;
                try {
                    outputs.Item(i,out device);
                    Active(device,found);
                } catch(COMException) {}
                finally { Release(device); }
            }
        } finally { Release(outputs); Release(audio); }
        return found;
    }
}

