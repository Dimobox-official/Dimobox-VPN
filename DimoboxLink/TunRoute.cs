using System;
using System.Collections.Generic;
using System.IO;
using System.Net;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Threading;
using System.Threading.Tasks;

namespace DimoboxLink
{
    // One immutable Windows interface per session. Do not retry on a different NIC.
    internal sealed class TunRoute
    {
        private readonly int index;
        private readonly IPAddress local, resolver;
        private readonly ulong luid;
        internal string Name { get; private set; }
        internal string Id { get; private set; }

        private TunRoute(NetworkInterface nic, int index, ulong luid, IPAddress local, IPAddress resolver)
        {
            Name = nic.Name;
            Id = nic.Id;
            this.index = index;
            this.luid = luid;
            this.local = local;
            this.resolver = resolver;
        }

        // netioapi.h MIB_IF_ROW2. The omitted fixed buffers are 2 WCHAR[257],
        // 2 UCHAR[32], and the tail of the row includes 20 ULONG64 counters.
        [StructLayout(LayoutKind.Explicit, Size = 1352)]
        private struct IfRow
        {
            [FieldOffset(0)] internal ulong Luid;
            [FieldOffset(8)] internal int Index;
            [FieldOffset(12)] internal Guid Guid;
            [FieldOffset(1152)] internal byte Flags;
            [FieldOffset(1156)] internal int Status;
        }

        [DllImport("iphlpapi.dll", ExactSpelling = true)]
        private static extern uint GetIfEntry2(ref IfRow row);

        private static bool Candidate(NetworkInterface nic)
        {
            if (nic.OperationalStatus != OperationalStatus.Up ||
                !nic.Supports(NetworkInterfaceComponent.IPv4)) return false;
            int type = (int)nic.NetworkInterfaceType;
            if (type == 53 || type == 131 || type == 23) return true; // virtual, tunnel, PPP
            if (type != 6) return false;
            // Some TAP drivers present themselves as Ethernet. Avoid VM switches.
            string desc = nic.Description.ToLowerInvariant();
            return desc.Contains("tap-") || desc.Contains("vpn") || desc.Contains("tunnel") ||
                   desc.Contains("wireguard") || desc.Contains("wintun");
        }

        private static bool Usable(IPAddress ip)
        {
            if (ip.AddressFamily != AddressFamily.InterNetwork || IPAddress.IsLoopback(ip)) return false;
            byte[] b = ip.GetAddressBytes();
            return b[0] != 0 && b[0] < 224 && !(b[0] == 169 && b[1] == 254);
        }

        internal static TunRoute[] List()
        {
            var result = new List<TunRoute>();
            try
            {
                foreach (NetworkInterface nic in NetworkInterface.GetAllNetworkInterfaces())
                {
                    try
                    {
                        if (!Candidate(nic)) continue;
                        var settings = nic.GetIPProperties();
                        var ipv4 = settings.GetIPv4Properties();
                        if (ipv4 == null || ipv4.Index <= 0 || ipv4.Index > 0xffffff) continue;
                        var row = new IfRow { Index = ipv4.Index };
                        Guid guid;
                        if (GetIfEntry2(ref row) != 0 || (row.Flags & 1) != 0 || row.Status != 1 ||
                            !Guid.TryParse(nic.Id, out guid) || row.Guid != guid) continue;
                        IPAddress address = null, dns = null;
                        foreach (var ip in settings.UnicastAddresses)
                            if (Usable(ip.Address) && ip.DuplicateAddressDetectionState ==
                                DuplicateAddressDetectionState.Preferred) { address = ip.Address; break; }
                        foreach (var server in settings.DnsAddresses)
                            if (Usable(server) && !server.Equals(address)) { dns = server; break; }
                        if (address != null && dns != null)
                            result.Add(new TunRoute(nic, row.Index, row.Luid, address, dns));
                    }
                    catch (NetworkInformationException) { }
                    catch (NotSupportedException) { }
                }
            }
            catch (NetworkInformationException) { }
            catch (EntryPointNotFoundException) { }
            catch (DllNotFoundException) { }
            return result.ToArray();
        }

        internal bool Running
        {
            get
            {
                foreach (var other in List())
                    if (other.Id == Id && other.index == index && other.luid == luid &&
                        other.local.Equals(local) && other.resolver.Equals(resolver)) return true;
                return false;
            }
        }

        private const SocketOptionName IpUnicastIf = (SocketOptionName)31;
        private void Pin(Socket socket)
        {
            // Winsock takes the interface index in network order and returns it in host order.
            socket.SetSocketOption(SocketOptionLevel.IP, IpUnicastIf, IPAddress.HostToNetworkOrder(index));
            socket.Bind(new IPEndPoint(local, 0));
            if ((int)socket.GetSocketOption(SocketOptionLevel.IP, IpUnicastIf) != index)
                throw new IOException();
        }

        private static byte[] Reply(byte code)
        {
            return new byte[] { 5, code, 0, 1, 0, 0, 0, 0, 0, 0 };
        }

        // The relay owns upstream and the handshake deadline, including on failure.
        internal async Task<byte[]> ConnectAsync(Socket upstream, byte[] request)
        {
            if (request == null || request.Length < 7 || request[0] != 5 || request[1] != 1 ||
                request[2] != 0 || upstream == null || upstream.AddressFamily != AddressFamily.InterNetwork ||
                upstream.SocketType != SocketType.Stream || upstream.IsBound) return Reply(1);
            int port = Word(request, request.Length - 2);
            if (port == 0) return Reply(2);
            try
            {
                IPAddress dest;
                if (request[3] == 1 && request.Length == 10)
                    dest = Address(request, 4);
                else if (request[3] == 3 && request.Length == 7 + request[4])
                {
                    string host = Encoding.ASCII.GetString(request, 5, request[4]).TrimEnd('.');
                    if (!IPAddress.TryParse(host, out dest))
                    {
                        if (!Running) return Reply(3);
                        dest = await ResolveAsync(host).ConfigureAwait(false);
                    }
                }
                else return Reply(8);
                if (dest == null) return Reply(4);
                if (!Usable(dest) || local.Equals(dest)) return Reply(2);
                if (!Running) return Reply(3);
                Pin(upstream);
                await upstream.ConnectAsync(new IPEndPoint(dest, port)).ConfigureAwait(false);
                var endpoint = (IPEndPoint)upstream.LocalEndPoint;
                if (!local.Equals(endpoint.Address) || !Running) return Reply(3);
                byte[] reply = Reply(0);
                Buffer.BlockCopy(local.GetAddressBytes(), 0, reply, 4, 4);
                reply[8] = (byte)(endpoint.Port >> 8);
                reply[9] = (byte)endpoint.Port;
                return reply;
            }
            catch (SocketException e) { return Reply((byte)(e.SocketErrorCode == SocketError.ConnectionRefused ? 5 : 4)); }
            catch (IOException) { return Reply(4); }
            catch (InvalidDataException) { return Reply(4); }
            catch (ObjectDisposedException) { return Reply(4); }
        }

        // A connected UDP socket accepts responses only from the selected adapter's DNS.
        // Never hand a name to Socket.Connect or the process-wide system resolver.
        private async Task<IPAddress> ResolveAsync(string host)
        {
            byte[] query = Query(host);
            using (var socket = new Socket(AddressFamily.InterNetwork, SocketType.Dgram, ProtocolType.Udp))
            using (var timer = new CancellationTokenSource(4500))
            using (timer.Token.Register(socket.Close))
            {
                Pin(socket);
                socket.Connect(new IPEndPoint(resolver, 53));
                if (await socket.SendAsync(new ArraySegment<byte>(query), SocketFlags.None)
                    .ConfigureAwait(false) != query.Length) return null;
                byte[] response = new byte[512];
                int size = await socket.ReceiveAsync(new ArraySegment<byte>(response), SocketFlags.None)
                    .ConfigureAwait(false);
                return Parse(host, query, response, size);
            }
        }

        private static byte[] Query(string host)
        {
            if (host.Length == 0 || host.Length > 253) throw new InvalidDataException();
            var id = new byte[2];
            using (var rng = RandomNumberGenerator.Create()) rng.GetBytes(id);
            var bytes = new List<byte> { id[0], id[1], 1, 0, 0, 1, 0, 0, 0, 0, 0, 0 };
            foreach (string label in host.Split('.'))
            {
                if (label.Length == 0 || label.Length > 63) throw new InvalidDataException();
                bytes.Add((byte)label.Length);
                foreach (char c in label)
                {
                    if (!IsLabel(c)) throw new InvalidDataException();
                    bytes.Add((byte)c);
                }
            }
            bytes.AddRange(new byte[] { 0, 0, 1, 0, 1 });
            return bytes.ToArray();
        }

        private static bool IsLabel(char c)
        {
            return c == '-' || c == '_' || (c >= '0' && c <= '9') ||
                (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
        }

        private static int Word(byte[] b, int p) { return (b[p] << 8) | b[p + 1]; }
        private static IPAddress Address(byte[] b, int p)
        {
            return new IPAddress(new byte[] { b[p], b[p + 1], b[p + 2], b[p + 3] });
        }

        private static string ReadName(byte[] msg, int size, ref int pos)
        {
            int p = pos, resume = -1;
            var result = new StringBuilder();
            for (int steps = 0; steps < 128 && p < size; steps++)
            {
                int n = msg[p++];
                if (n == 0)
                {
                    pos = resume < 0 ? p : resume;
                    return result.ToString();
                }
                if ((n & 192) == 192)
                {
                    if (p >= size) break;
                    int pointer = ((n & 63) << 8) | msg[p];
                    if (pointer >= p - 1 || pointer < 12) break;
                    if (resume < 0) resume = p + 1;
                    p = pointer;
                    continue;
                }
                if (n > 63 || p + n > size) break;
                if (result.Length > 0) result.Append('.');
                if (result.Length + n > 253) break;
                while (n-- > 0)
                {
                    char c = (char)msg[p++];
                    if (!IsLabel(c)) throw new InvalidDataException();
                    result.Append(c);
                }
            }
            throw new InvalidDataException();
        }

        private static IPAddress Parse(string host, byte[] query, byte[] msg, int size)
        {
            if (size < query.Length || Word(msg, 0) != Word(query, 0) ||
                (msg[2] & 0xfa) != 0x80 || (msg[3] & 15) != 0 || Word(msg, 4) != 1) return null;
            int p = 12;
            if (!host.Equals(ReadName(msg, size, ref p), StringComparison.OrdinalIgnoreCase) ||
                p + 4 > size || Word(msg, p) != 1 || Word(msg, p + 2) != 1) return null;
            p += 4;
            int count = Word(msg, 6);
            for (int i = 0; i < count; i++)
            {
                string owner = ReadName(msg, size, ref p);
                if (p + 10 > size) return null;
                int type = Word(msg, p), cls = Word(msg, p + 2), length = Word(msg, p + 8);
                p += 10;
                if (p + length > size) return null;
                if (cls == 1 && host.Equals(owner, StringComparison.OrdinalIgnoreCase))
                {
                    if (type == 1 && length == 4) return Address(msg, p);
                    if (type == 5)
                    {
                        int end = p;
                        host = ReadName(msg, size, ref end);
                        if (end != p + length) return null;
                    }
                }
                p += length;
            }
            return null;
        }
    }
}
