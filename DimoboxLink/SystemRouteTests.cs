using System;
using System.Linq;
using System.Net;
using System.Net.Sockets;
using System.Text;
using System.Threading.Tasks;

namespace DimoboxLink
{
    // Both DNS and transport are fakes. This test never contacts another host.
    internal static class SystemRouteTests
    {
        static byte[] Name(string host)
        {
            return new byte[] { 5, 1, 0, 3, (byte)host.Length }.Concat(Encoding.ASCII.GetBytes(host))
                .Concat(new byte[] { 1, 187 }).ToArray();
        }

        static void Check(bool ok)
        {
            if (!ok) throw new Exception("System route assertion failed");
        }

        static int Main()
        {
            int calls = 0, dns = 0, tcp = 0, allowCount = 3;
            IPAddress target = IPAddress.Parse("1.1.1.1");
            var answer = new[] { IPAddress.IPv6Loopback, target };
            var route = new SystemRoute(() => ++calls <= allowCount,
                name => {
                    Check(name == "example.org.");
                    dns++;
                    return Task.FromResult(answer);
                },
                (socket, endpoint) => {
                    Check(endpoint.Address.Equals(target) && endpoint.Port == 443);
                    tcp++;
                    return Task.FromResult(new IPEndPoint(IPAddress.Loopback, 12345));
                });
            using (var socket = new Socket(AddressFamily.InterNetwork, SocketType.Stream, ProtocolType.Tcp))
            {
                Func<byte[], byte> run = data => {
                    calls = dns = tcp = 0;
                    byte[] reply = route.ConnectAsync(socket, data).GetAwaiter().GetResult();
                    Check(reply.Length == 10 && reply[0] == 5 && reply[3] == 1);
                    return reply[1];
                };
                for (allowCount = 0; allowCount <= 3; allowCount++)
                {
                    Check(run(Name("Example.ORG.")) == (allowCount == 3 ? 0 : 2));
                    Check(dns == (allowCount >= 1 ? 1 : 0) && tcp == (allowCount >= 2 ? 1 : 0));
                }
                Check(run(new byte[] { 5, 1, 0, 1, 1, 1, 1, 1, 1, 187 }) == 0 && dns == 0 && tcp == 1);
                Check(run(Name("1.1.1.1")) == 0 && dns == 0 && tcp == 1);
                answer = new[] { IPAddress.IPv6Loopback };
                Check(run(Name("example.org")) == 4 && dns == 1 && tcp == 0);
                foreach (string ip in new[] { "0.0.0.0", "10.1.1.1", "100.64.1.1", "127.0.0.1",
                    "169.254.169.254", "172.20.1.1", "192.0.2.1", "192.168.1.1", "198.18.1.1",
                    "198.51.100.1", "203.0.113.1", "224.1.1.1", "255.255.255.255" })
                {
                    answer = new[] { IPAddress.Parse(ip) };
                    Check(run(Name("example.org")) == 2 && dns == 1 && tcp == 0);
                    Check(run(Name(ip)) == 2 && dns == 0 && tcp == 0);
                }
                foreach (string bad in new[] { "", "localhost", "a.local", "a.home.arpa", "a..com", "a.3",
                    "a.123", "a.b..", "name/host.org", "a\0b.org", "127.1", "::1", "-abc.org" })
                    Check(run(Name(bad)) != 0 && dns == 0 && tcp == 0);
                Check(run(null) == 1 && run(new byte[] { 5, 1, 0 }) == 1);
                Check(run(new byte[] { 5, 3, 0, 1, 1, 1, 1, 1, 1, 187 }) == 7);
                Check(run(new byte[] { 5, 1, 0, 1, 1, 1, 1, 1, 0, 0 }) == 2);
                Check(run(new byte[] { 5, 1, 0, 3, 200, 1, 187 }) == 8);
            }
            Console.WriteLine("PASS: system TCP, DNS, policy changes, address filtering, malformed requests (offline)");
            return 0;
        }
    }
}
