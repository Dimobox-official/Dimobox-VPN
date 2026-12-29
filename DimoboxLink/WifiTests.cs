using System;
using System.IO;
using System.Net;
using System.Net.Sockets;
using System.Threading;

namespace DimoboxLink
{
    internal static class WifiTests
    {
        static void Assert(bool expected, string message)
        {
            if (!expected) throw new Exception(message);
        }

        static void Profiles(string dir)
        {
            string first=Path.Combine(dir,"first");
            Assert(!WifiProfile.Load(first,true).Quattro && Directory.Exists(first), "first run without app folder");
            Directory.Delete(first);
            string original=Path.Combine(dir,"route.txt");
            File.WriteAllText(original,"local\n1080");
            Assert(WifiProfile.Load(dir,false)==null, "upgrades keep previous settings");
            Assert(!WifiProfile.Load(dir,true).Quattro, "new installations use Windows Wi-Fi");
            foreach (bool strict in new[] { false, true })
            {
                WifiProfile.Save(dir,new WifiProfile(strict));
                var p=WifiProfile.Load(dir,false);
                Assert(p.Mode==(strict?"wifiq":"wifi"), "route persistence");
                Assert(File.ReadAllText(Path.Combine(dir,"wifi-mode.txt"))==p.Mode, "network identifier saved");
            }
            WifiProfile.Save(dir,null);
            Assert(WifiProfile.Load(dir,true)==null && File.ReadAllText(original)=="local\n1080", "normal route changed");
            File.Delete(Path.Combine(dir,"wifi-mode.txt"));
            File.Delete(original);
        }

        static void Counters(string dir)
        {
            var now=new DateTime(2026,12,31);
            string main=Path.Combine(dir,"usage.txt"), other=Path.Combine(dir,"usage-wifi.txt");
            var normal=new Budget(main,()=>now);
            var wifi=new Budget(other,()=>now,true);
            // Advance the counter only, no network traffic and no large allocations.
            int gb=(int)Budget.GB;
            for(int i=0;i<51;++i)
            {
                Assert(wifi.Reserve(gb)==gb && !wifi.Full,"unexpected wifi cap");
                Assert(normal.Reserve(gb)==(i<45?gb:0),"normal cap changed");
            }
            normal.Save(); wifi.Save();
            normal=new Budget(main,()=>now);
            wifi=new Budget(other,()=>now,true);
            Assert(wifi.Used==51L*gb && !wifi.Full && normal.Used==45L*gb && normal.Full, "counter isolation");
            now=now.AddDays(1);
            wifi.Tick();
            Assert(wifi.Used==0 && normal.Full,"rollover isolation");
            normal.Tick();
            Assert(!normal.Full && normal.Hard,"normal limits preserved");
            using(var s=new Session("wifi","",normal))
            {
                try { s.Start(); throw new Exception("wrong budget accepted"); }
                catch(InvalidOperationException) { Assert(s.Router==null,"unexpected listener"); }
            }
            File.Delete(main); File.Delete(other);
        }

        static void Change()
        {
            int current=1, stopped=0;
            using(var relay=new Relay(1,n=>n,n=>{}))
            using(var peer=new TcpClient())
            using(var watch=new WifiWatch(()=>Volatile.Read(ref current)==1,
                ()=>{ relay.Dispose(); Interlocked.Increment(ref stopped); }))
            {
                int port=relay.Start();
                peer.Connect(IPAddress.Loopback,port);
                var stream=peer.GetStream();
                peer.ReceiveTimeout=4000;
                stream.Write(new byte[] {5,1,0},0,3);
                Assert(stream.ReadByte()==5 && stream.ReadByte()==0, "SOCKS negotiation");
                Volatile.Write(ref current,0);
                Assert(SpinWait.SpinUntil(()=>Volatile.Read(ref stopped)>0,4500),"change not observed");
                Volatile.Write(ref current,1);
                Assert(!watch.Valid && relay.Active==0 && stopped==1,"session resumed unexpectedly");
                try { Assert(stream.ReadByte()==-1,"connection not closed"); }
                catch(IOException ex)
                {
                    var error=ex.InnerException as SocketException;
                    if(error==null || error.SocketErrorCode!=SocketError.ConnectionReset) throw;
                }
            }
            try
            {
                using(new WifiWatch(()=>false,()=>{})) throw new Exception("wrong profile accepted");
            }
            catch(InvalidOperationException) {}
        }

        static int Main()
        {
            string dir=Directory.CreateDirectory(Path.Combine(Path.GetTempPath(),"LinkWifi-"+Guid.NewGuid().ToString("N"))).FullName;
            Profiles(dir);
            Counters(dir);
            Directory.Delete(dir);
            Change();
            Console.WriteLine("PASS: no saved network IDs, simulated 51 GB, normal 45 GB cap, month rollover, disconnect on change");
            return 0;
        }
    }
}
