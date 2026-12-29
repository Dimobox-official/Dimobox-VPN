using System;
using System.Diagnostics;
using System.IO;
using System.Net.NetworkInformation;
using System.Text;
using System.Threading;

namespace DimoboxLink
{
    // Keep the existing route and counters intact. The saved setting contains
    // only a mode, never the ID or name of a network (public distribution).
    internal sealed class WifiProfile
    {
        internal readonly bool Quattro;
        internal string Mode { get { return Quattro ? "wifiq" : "wifi"; } }

        internal WifiProfile(bool quattro)
        {
            Quattro = quattro;
        }

        const string FileName = "wifi-mode.txt";
        internal static WifiProfile Load(string dir, bool fresh)
        {
            Directory.CreateDirectory(dir);
            string path = Path.Combine(dir, FileName);
            string mode;
            try { mode = File.ReadAllText(path).Trim(); }
            catch(FileNotFoundException) { return fresh ? new WifiProfile(false) : null; }
            if(mode=="normal") return null;
            if(mode!="wifi" && mode!="wifiq") throw new InvalidDataException("Проверьте файл wifi-mode.txt.");
            return new WifiProfile(mode=="wifiq");
        }

        internal static void Save(string dir, WifiProfile profile)
        {
            var path = Path.Combine(dir, FileName);
            string temp = path + ".new";
            File.WriteAllText(temp, profile==null ? "normal" : profile.Mode, Encoding.ASCII);
            if(File.Exists(path)) File.Replace(temp, path, null);
            else File.Move(temp, path);
        }
    }

    // One network per session. A change invalidates this watch permanently.
    // Queries run off the UI thread, never once per packet. Polling is a guard
    // against accidental changes, not interface binding or a system kill switch.
    internal sealed class WifiWatch : IDisposable
    {
        readonly Func<bool> matches;
        readonly Action stop;
        readonly Stopwatch time = Stopwatch.StartNew();
        readonly Timer poll;
        long lastCheck;
        int checking, lost, disposed;

        internal WifiWatch(Func<bool> matches, Action stop)
        {
            this.matches = matches;
            this.stop = stop;
            poll = new Timer(Check, null, Timeout.Infinite, Timeout.Infinite);
            try
            {
                NetworkChange.NetworkAddressChanged += Changed;
                Check(null);
                if (!Valid) throw new InvalidOperationException(
                    "Сеть Wi-Fi изменилась или недоступна. Проверьте подключение и повторите.");
                poll.Change(1000, 1000);
            }
            catch { Dispose(); throw; }
        }

        internal bool Valid
        {
            get { return Volatile.Read(ref lost) == 0 && Volatile.Read(ref disposed) == 0 &&
                time.ElapsedMilliseconds - Interlocked.Read(ref lastCheck) < 4000; }
        }

        void Changed(object sender, EventArgs args)
        {
            ThreadPool.QueueUserWorkItem(Check);
        }
        void Check(object unused)
        {
            if (Volatile.Read(ref disposed) != 0 || Volatile.Read(ref lost) != 0) return;
            if (Interlocked.CompareExchange(ref checking, 1, 0) != 0)
            {
                if (!Valid) Lose();
                return;
            }
            try
            {
                if (!Valid || !matches() || !Valid) Lose();
                else Interlocked.Exchange(ref lastCheck, time.ElapsedMilliseconds);
            }
            catch { Lose(); }
            finally { Volatile.Write(ref checking, 0); }
        }
        void Lose()
        {
            if (Interlocked.Exchange(ref lost, 1) == 0) stop();
        }
        public void Dispose()
        {
            if (Interlocked.Exchange(ref disposed, 1) != 0) return;
            poll.Dispose();
            NetworkChange.NetworkAddressChanged -= Changed;
        }
    }
}
