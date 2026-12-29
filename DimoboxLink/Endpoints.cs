using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.IO;
using System.Net;
using System.Net.Sockets;
using System.Runtime.InteropServices;

namespace DimoboxLink
{
    internal static class Endpoints
    {
        private const int DefaultPort = 16757;
        private const int ProbeMillis = 2200;

        [DllImport("iphlpapi.dll", ExactSpelling = true)]
        private static extern uint GetExtendedTcpTable([Out] byte[] table, ref int size,
            [MarshalAs(UnmanagedType.Bool)] bool sorted, int family, int tableClass, int reserved);

        private static readonly string[] KnownVpn = {
            "quattro-tunnel", "Happ", "Incy", "sing-box", "xray", "v2ray", "mihomo", "clash",
            "openflux-windows-amd64"
        };
        private static readonly int[] UsualPorts = { DefaultPort, 1080, 10808, 2080, 7891, 7890 };

        private static string ProcessName(int pid)
        {
            if (pid <= 0) return string.Empty;
            try
            {
                using (Process p = Process.GetProcessById(pid))
                {
                    if (p.ProcessName != "box") return p.ProcessName;
                    string root = Path.GetFullPath(Path.Combine(AppDomain.CurrentDomain.BaseDirectory, ".."));
                    return string.Equals(p.MainModule.FileName,Path.Combine(root,"box.exe"),StringComparison.OrdinalIgnoreCase)
                        && File.Exists(Path.Combine(root,"DimoboxVPNClient.exe")) ? "Dimobox VPN" : "";
                }
            }
            catch (ArgumentException) { return string.Empty; }
            catch (InvalidOperationException) { return string.Empty; }
            catch (Win32Exception) { return string.Empty; }
        }

        private static Dictionary<int, int> Listeners()
        {
            const int AfInet = 2, OwnerPidListener = 3, RowSize = 24;
            const uint InsufficientBuffer = 122;
            var result = new Dictionary<int, int>();
            int size = 4096;
            for (int attempt = 0; attempt < 4 && size >= 4 && size <= 16777216; attempt++)
            {
                byte[] table = new byte[size];
                uint error = GetExtendedTcpTable(table, ref size, false, AfInet, OwnerPidListener, 0);
                if (error == InsufficientBuffer) continue;
                if (error != 0) break;
                // MIB_TCPTABLE_OWNER_PID begins with a DWORD count. Each IPv4 row
                // has six DWORD fields, with the local address and port in network order.
                int count = BitConverter.ToInt32(table, 0);
                if (count < 0 || count > (table.Length - 4) / RowSize) break;
                for (int i = 0, offset = 4; i < count; i++, offset += RowSize)
                {
                    if (BitConverter.ToInt32(table, offset) != 2 ||
                        table[offset + 4] != 127 || table[offset + 5] != 0 ||
                        table[offset + 6] != 0 || table[offset + 7] != 1) continue;
                    int port = (table[offset + 8] << 8) | table[offset + 9];
                    int pid = BitConverter.ToInt32(table, offset + 20);
                    // Fail closed on ambiguous ownership of a shared port.
                    result[port] = result.ContainsKey(port) ? 0 : pid;
                }
                break;
            }
            return result;
        }

        internal static int Owner(int port)
        {
            int current;
            return Listeners().TryGetValue(port, out current) ? current : 0;
        }

        internal static bool OwnedBy(int port, int pid)
        {
            int current;
            return pid > 0 && Listeners().TryGetValue(port, out current) && current == pid;
        }

        internal static bool StillListening(int port, string name)
        {
            int pid;
            return !string.IsNullOrEmpty(name) && Listeners().TryGetValue(port, out pid) &&
                string.Equals(name, ProcessName(pid), StringComparison.OrdinalIgnoreCase);
        }

        internal static int FindQuattro()
        {
            string unused;
            int port = FindKnown(true, out unused);
            if (port != 0) return port;
            // A busy local tunnel can time out during the SOCKS greeting.
            // Retry once from a fresh owner table, never try another VPN.
            System.Threading.Thread.Sleep(300);
            return FindKnown(true, out unused);
        }

        internal static int FindDimobox()
        {
            foreach (var pair in Listeners())
                if (ProcessName(pair.Value)=="Dimobox VPN" && IsSocks(pair.Key) && OwnedBy(pair.Key,pair.Value))
                    return pair.Key;
            return 0;
        }

        internal static int FindWarp()
        {
            // WARP's local SOCKS port can be changed in the desktop app.
            // Only contact loopback listeners of the WARP service.
            foreach (var pair in Listeners())
                if (string.Equals(ProcessName(pair.Value),"warp-svc",StringComparison.OrdinalIgnoreCase)
                    && OwnedBy(pair.Key,pair.Value) && IsSocks(pair.Key) && OwnedBy(pair.Key,pair.Value))
                    return pair.Key;
            return 0;
        }

        internal static int FindVpn(out string name)
        {
            return FindKnown(false, out name);
        }

        private static int FindKnown(bool onlyQuattro, out string name)
        {
            name = string.Empty;
            var candidates = Listeners();
            var ports = new List<int>(candidates.Keys);
            ports.Sort();
            ports.Reverse();
            for (int i = UsualPorts.Length - 1; i >= 0; --i)
                if (ports.Remove(UsualPorts[i])) ports.Insert(0, UsualPorts[i]);
            var owners = new Dictionary<int, string>();
            for (int i = 0; i < (onlyQuattro ? 1 : KnownVpn.Length); ++i)
            {
                foreach (int port in ports)
                {
                    int pid = candidates[port];
                    string owner;
                    if (!owners.TryGetValue(pid, out owner)) owners[pid] = owner = ProcessName(pid);
                    if (!string.Equals(owner, KnownVpn[i], StringComparison.OrdinalIgnoreCase)) continue;
                    // Skip Quattro's HTTP and management ports and the usual Clash API.
                    if (i == 0 && (port == 16756 || port == 8965)) continue;
                    if (port == 9090 && (KnownVpn[i] == "mihomo" || KnownVpn[i] == "clash")) continue;
                    if (!OwnedBy(port, pid) || !IsSocks(port) || !OwnedBy(port, pid)) continue;
                    name = owner;
                    return port;
                }
            }
            return 0;
        }

        internal static bool IsSocks(int port)
        {
            if (port < 1 || port > 65535) return false;
            var clock = Stopwatch.StartNew();
            try
            {
                using (var client = new TcpClient(AddressFamily.InterNetwork))
                {
                    var connecting = client.ConnectAsync(IPAddress.Loopback, port);
                    int left = ProbeMillis - (int)clock.ElapsedMilliseconds;
                    if (left <= 0 || !connecting.Wait(left)) return false;
                    using (var stream = client.GetStream())
                    {
                        left = ProbeMillis - (int)clock.ElapsedMilliseconds;
                        if (left <= 0) return false;
                        stream.WriteTimeout = left;
                        stream.Write(new byte[] { 5, 1, 0 }, 0, 3);
                        // Only negotiate SOCKS5 with no authentication. Never issue CONNECT.
                        for (int i = 0; i < 2; i++)
                        {
                            left = ProbeMillis - (int)clock.ElapsedMilliseconds;
                            if (left <= 0) return false;
                            stream.ReadTimeout = left;
                            if (stream.ReadByte() != (i == 0 ? 5 : 0)) return false;
                        }
                        return true;
                    }
                }
            }
            catch (SocketException) { return false; }
            catch (IOException) { return false; }
            catch (AggregateException) { return false; }
        }
    }
}
