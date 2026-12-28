using System;
using System.Text;
using System.Runtime.InteropServices;
using Windows.Media.Control;

class Media {
    static string Enc(string x) {
        return Convert.ToBase64String(Encoding.UTF8.GetBytes(x ?? ""));
    }
    static T Wait<T>(Windows.Foundation.IAsyncOperation<T> op) {
        for(int i=0;i<100 && op.Status==Windows.Foundation.AsyncStatus.Started;i++)
            System.Threading.Thread.Sleep(20);
        if(op.Status==Windows.Foundation.AsyncStatus.Started) {
            op.Cancel();
            throw new TimeoutException();
        }
        return op.GetResults();
    }
    static void Report(string app,string title,string artist) {
        Console.WriteLine(Enc(app)+"|"+Enc(title)+"|"+Enc(artist));
    }
    static void Main(string[] args) {
        if(args.Length==0) {
            Run(null,0);
            return;
        }
        int pid,seconds;
        if(args.Length!=3 || !int.TryParse(args[0],out pid) ||
           !int.TryParse(args[1],out seconds) || seconds<5 || seconds>60) return;
        try {
            using(var owner=System.Diagnostics.Process.GetProcessById(pid)) {
                owner.Exited+=delegate { Environment.Exit(0); };
                owner.EnableRaisingEvents=true;
                if(!owner.HasExited) Run(args[2],seconds);
            }
        } catch(ArgumentException) {} catch(InvalidOperationException) {}
    }
    static void Run(string mode,int seconds) {
        GlobalSystemMediaTransportControlsSessionManager manager=null;
        string line;
        while((line=mode ?? Console.ReadLine())!=null) {
            bool available=false, denied=false;
            var sources=new System.Collections.Generic.HashSet<string>(StringComparer.OrdinalIgnoreCase);
            try {
                if(manager==null)
                    manager=Wait(GlobalSystemMediaTransportControlsSessionManager.RequestAsync());
                foreach(var session in manager.GetSessions()) {
                    try {
                        var playback=session.GetPlaybackInfo();
                        if(playback==null || playback.PlaybackStatus!=GlobalSystemMediaTransportControlsSessionPlaybackStatus.Playing)
                            continue;
                        string app=session.SourceAppUserModelId;
                        string name="",artist="";
                        if(line=="details") {
                            try {
                                var info=Wait(session.TryGetMediaPropertiesAsync());
                                if(info!=null) { name=info.Title; artist=info.Artist; }
                            } catch(Exception) { /* Status remains useful without metadata. */ }
                        }
                        Report(app,name,artist);
                        sources.Add(System.IO.Path.GetFileNameWithoutExtension(app));
                    } catch(Exception e) {
                        denied |= e.HResult==unchecked((int)0x80070005);
                    }
                }
                available=true;
            } catch(Exception e) {
                denied |= e.HResult==unchecked((int)0x80070005);
                manager=null;
            }
            try {
                foreach(string app in CloudAudio.Playing()) {
                    if(!sources.Contains(app)) Report(app+".exe","","");
                }
            } catch(Exception) { /* Keep sessions from other players. */ }
            Console.WriteLine(denied ? "!denied" : available ? "." : "!");
            Console.Out.Flush();
            if(seconds>0) System.Threading.Thread.Sleep(seconds*1000);
        }
    }
}
