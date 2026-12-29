using System;
using System.Collections.Generic;
using System.Net;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Text;
using System.Threading.Tasks;

namespace DimoboxLink
{
    // Explicit Windows route only. Keep the system resolver and routing table,
    // including the user's VPN. Never bind to the underlying Wi-Fi adapter.
    internal sealed class SystemRoute
    {
        readonly Func<bool> allowed;
        readonly Func<string, Task<IPAddress[]>> resolve;
        readonly Func<Socket, IPEndPoint, Task<IPEndPoint>> connect;
        readonly HashSet<IPAddress> local = new HashSet<IPAddress>();

        internal SystemRoute(Func<bool> allowed)
            : this(allowed, Dns.GetHostAddressesAsync, Dial)
        {
            foreach (var nic in NetworkInterface.GetAllNetworkInterfaces())
                foreach (var addr in nic.GetIPProperties().UnicastAddresses)
                    local.Add(addr.Address);
        }

        internal SystemRoute(Func<bool> allowed, Func<string, Task<IPAddress[]>> resolve,
            Func<Socket, IPEndPoint, Task<IPEndPoint>> connect)
        {
            if (allowed == null || resolve == null || connect == null) throw new ArgumentNullException();
            this.allowed = allowed;
            this.resolve = resolve;
            this.connect = connect;
        }

        static async Task<IPEndPoint> Dial(Socket socket, IPEndPoint endpoint)
        {
            await socket.ConnectAsync(endpoint).ConfigureAwait(false);
            return (IPEndPoint)socket.LocalEndPoint;
        }

        static bool Public(IPAddress address)
        {
            if (address.AddressFamily != AddressFamily.InterNetwork) return false;
            byte[] b = address.GetAddressBytes();
            int a = b[0], n = b[1], m = b[2];
            if (a == 0 || a == 10 || a == 127 || a >= 224) return false;
            if (a == 100 && n >= 64 && n <= 127) return false;
            if (a == 169 && n == 254 || a == 172 && n >= 16 && n <= 31) return false;
            if (a == 192 && (n == 168 || n == 0 && (m == 0 || m == 2) || n == 88 && m == 99)) return false;
            if (a == 198 && (n == 18 || n == 19 || n == 51 && m == 100)) return false;
            return !(a == 203 && n == 0 && m == 113);
        }

        static bool WebHost(string name)
        {
            if (name.Length > 253 || name.IndexOf('.') < 1) return false;
            foreach (string part in name.Split('.'))
            {
                if (part.Length < 1 || part.Length > 63 || part[0] == '-' || part[part.Length-1] == '-') return false;
                foreach (char c in part)
                    if (!(c >= 'a' && c <= 'z' || c >= '0' && c <= '9' || c == '-')) return false;
            }
            string suffix = name.Substring(name.LastIndexOf('.') + 1);
            return suffix[0] >= 'a' && suffix[0] <= 'z' && suffix != "localhost" &&
                suffix != "local" && suffix != "lan" && suffix != "internal" && suffix != "home" &&
                suffix != "arpa" && suffix != "onion" && suffix != "invalid" && suffix != "test";
        }

        static byte[] Reply(byte code)
        {
            return new byte[] { 5, code, 0, 1, 0, 0, 0, 0, 0, 0 };
        }

        // Relay owns the socket and enforces its handshake deadline.
        internal async Task<byte[]> ConnectAsync(Socket upstream, byte[] request)
        {
            if (request == null || request.Length < 7 || request[0] != 5 || request[2] != 0 ||
                upstream == null || upstream.AddressFamily != AddressFamily.InterNetwork ||
                upstream.SocketType != SocketType.Stream || upstream.IsBound) return Reply(1);
            if (request[1] != 1) return Reply(7);
            int port = request[request.Length-2] * 256 + request[request.Length-1];
            if (port == 0) return Reply(2);
            try
            {
                IPAddress address;
                if (request[3] == 1 && request.Length == 10)
                    address = new IPAddress(new byte[] { request[4], request[5], request[6], request[7] });
                else if (request[3] == 3 && request[4] > 0 && request.Length == 7 + request[4])
                {
                    string host = Encoding.ASCII.GetString(request, 5, request[4]).ToLowerInvariant();
                    if (host.EndsWith(".", StringComparison.Ordinal)) host = host.Substring(0, host.Length-1);
                    if (!IPAddress.TryParse(host, out address))
                    {
                        if (!WebHost(host) || !allowed()) return Reply(2);
                        // Absolute DNS name prevents appending a local search suffix.
                        var answers = await resolve(host + ".").ConfigureAwait(false);
                        address = Array.Find(answers, ip => ip.AddressFamily == AddressFamily.InterNetwork);
                        if (address == null) return Reply(4);
                    }
                    else if (address.ToString() != host) return Reply(2);
                }
                else return Reply(8);

                // Connect to the checked numeric address, never resolve the name twice.
                if (!Public(address) || local.Contains(address) || !allowed()) return Reply(2);
                var endpoint = await connect(upstream, new IPEndPoint(address, port)).ConfigureAwait(false);
                if (!allowed()) return Reply(2);
                byte[] result = Reply(0);
                Buffer.BlockCopy(endpoint.Address.GetAddressBytes(), 0, result, 4, 4);
                result[8] = (byte)(endpoint.Port >> 8);
                result[9] = (byte)endpoint.Port;
                return result;
            }
            catch (SocketException e) { return Reply((byte)(e.SocketErrorCode == SocketError.ConnectionRefused ? 5 : 4)); }
            catch (ObjectDisposedException) { return Reply(4); }
            catch (ArgumentException) { return Reply(4); }
        }
    }
}
