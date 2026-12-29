// Build with csc /langversion:5 Relay.cs RelayTests.cs. All peers use loopback.
using System;
using System.IO;
using System.Linq;
using System.Net;
using System.Net.Sockets;
using System.Text;
using System.Threading;

namespace DimoboxLink
{
    internal static class RelayTests
    {
        const int TimeoutMs = 5000;

        sealed class Budget
        {
            public int Remaining;
            public Budget(int n) { Remaining = n; }
            public int Reserve(int n)
            {
                lock (this)
                {
                    int take = Math.Min(n, Remaining);
                    Remaining -= take;
                    return take;
                }
            }
            public void Refund(int n) { lock (this) Remaining += n; }
        }

        static void Check(bool ok, string detail)
        {
            if (!ok) throw new Exception(detail);
        }

        static int Port(TcpListener server) { return ((IPEndPoint)server.LocalEndpoint).Port; }

        static byte[] Read(NetworkStream stream, int size)
        {
            byte[] data = new byte[size];
            for (int n = 0; n < size; )
            {
                int count = stream.Read(data, n, size - n);
                Check(count > 0, "Unexpected EOF");
                n += count;
            }
            return data;
        }

        static void Send(NetworkStream stream, params byte[] data)
        {
            stream.Write(data, 0, data.Length);
        }

        static void ExpectEnd(NetworkStream stream)
        {
            try { Check(stream.ReadByte() == -1, "Excess data received"); }
            catch (IOException e)
            {
                var error = e.InnerException as SocketException;
                if (error == null || (error.SocketErrorCode != SocketError.ConnectionReset &&
                                      error.SocketErrorCode != SocketError.ConnectionAborted)) throw;
            }
        }

        static NetworkStream Connect(TcpClient client, int port)
        {
            client.Connect(IPAddress.Loopback, port);
            client.ReceiveTimeout = client.SendTimeout = TimeoutMs;
            return client.GetStream();
        }

        static byte[] DomainRequest()
        {
            var name = Encoding.ASCII.GetBytes("Test.invalid");
            return new byte[] { 5, 1, 0, 3, (byte)name.Length }
                .Concat(name).Concat(new byte[] { 1, 187 }).ToArray();
        }

        // Act as both client and proxy. The requested destination is never dialled.
        static TcpClient Handshake(NetworkStream browser, TcpListener server, byte[] request, byte status)
        {
            Send(browser, 5, 1, 0);
            Send(browser, request);
            Check(SpinWait.SpinUntil(server.Pending, TimeoutMs), "Proxy did not receive CONNECT");
            TcpClient peer = server.AcceptTcpClient();
            try
            {
                peer.ReceiveTimeout = peer.SendTimeout = TimeoutMs;
                NetworkStream proxy = peer.GetStream();
                var hello = Read(proxy, 2);
                Check(hello[0] == 5 && Read(proxy, hello[1]).Contains((byte)0), "Proxy auth");
                Send(proxy, 5, 0);
                Check(Read(proxy, request.Length).SequenceEqual(request), "Destination changed");
                Send(proxy, 5, status, 0, 1, 127, 0, 0, 1, 1, 2);
                Check(Read(browser, 2).SequenceEqual(new byte[] { 5, 0 }), "Client auth");
                var reply = Read(browser, 4);
                Check(reply[0] == 5 && (reply[1] == 0) == (status == 0), "CONNECT status");
                int bytes = reply[3] == 1 ? 4 : reply[3] == 4 ? 16 : Read(browser, 1)[0];
                Read(browser, bytes + 2);
                return peer;
            }
            catch { peer.Close(); throw; }
        }

        static void CheckDisposal(TcpListener server)
        {
            var budget = new Budget(100);
            using (var relay = new Relay(Port(server), budget.Reserve, budget.Refund))
            using (var client = new TcpClient())
            using (var idle = new TcpClient())
            {
                int port = relay.Start();
                NetworkStream browser = Connect(client, port);
                using (var peer = Handshake(browser, server, DomainRequest(), 0))
                {
                    var proxy = peer.GetStream();
                    Check(relay.Active > 0, "Missing active connection");
                    Send(proxy, 7);
                    Check(browser.ReadByte() == 7, "Download");
                    var incomplete = Connect(idle, port);
                    Send(incomplete, 5);
                    Check(SpinWait.SpinUntil(() => relay.Active == 2, TimeoutMs), "Incomplete socket not accepted");
                    relay.Dispose();
                    ExpectEnd(proxy);
                    ExpectEnd(browser);
                    ExpectEnd(incomplete);
                    Check(SpinWait.SpinUntil(() => relay.Active == 0, TimeoutMs), "Relay still active");
                }
            }
        }

        static void CheckLimit(TcpListener server)
        {
            var budget = new Budget(7);
            using (var relay = new Relay(Port(server), budget.Reserve, budget.Refund))
            using (var client = new TcpClient())
            {
                NetworkStream browser = Connect(client, relay.Start());
                using (var peer = Handshake(browser, server, DomainRequest(), 0))
                {
                    NetworkStream proxy = peer.GetStream();
                    Check(budget.Remaining == 7, "Handshake charged");
                    Send(browser, 10, 11, 12);
                    Check(Read(proxy, 3).SequenceEqual(new byte[] { 10, 11, 12 }), "Upload");
                    Send(proxy, 1, 2, 3, 4, 5, 6);
                    Check(Read(browser, 4).SequenceEqual(new byte[] { 1, 2, 3, 4 }), "Download limit");
                    ExpectEnd(browser);
                    Check(budget.Remaining == 0, "Bidirectional accounting");
                    Check(relay.Up == 3 && relay.Down == 4 && relay.Summary.Contains("443 — 1"), "Traffic summary");
                }
            }
        }

        static void CheckRejection(TcpListener server, TcpListener destination)
        {
            var budget = new Budget(10);
            using (var relay = new Relay(Port(server), budget.Reserve, budget.Refund))
            using (var client = new TcpClient())
            {
                int port = Port(destination);
                var request = new byte[] { 5, 1, 0, 1, 127, 0, 0, 1, (byte)(port >> 8), (byte)port };
                var browser = Connect(client, relay.Start());
                using (var peer = Handshake(browser, server, request, 5))
                {
                    ExpectEnd(browser);
                    Check(SpinWait.SpinUntil(() => relay.Failed > 0, TimeoutMs), "Rejection not counted");
                    Check(!destination.Pending(), "Unexpected direct connection");
                    Check(budget.Remaining == 10, "Rejection charged");
                }
            }
        }

        static void CheckUnsupported(TcpListener server)
        {
            var budget = new Budget(1);
            using (var relay = new Relay(Port(server), budget.Reserve, budget.Refund))
            {
                int port = relay.Start();
                using (var client = new TcpClient())
                {
                    var browser = Connect(client, port);
                    Send(browser, 5, 1, 2);
                    Check(Read(browser, 2).SequenceEqual(new byte[] { 5, 255 }), "Unexpected auth method");
                    ExpectEnd(browser);
                }
                using (var client = new TcpClient())
                {
                    var browser = Connect(client, port);
                    Send(browser, 5, 2, 2, 0);
                    Check(Read(browser, 2).SequenceEqual(new byte[] { 5, 0 }), "No auth unsupported");
                    Send(browser, 5, 3, 0, 1, 0, 0, 0, 0, 0, 0);
                    Check(Read(browser, 10)[1] == 7, "UDP was not rejected");
                }
                Check(!server.Pending(), "Unsupported method forwarded");
            }
        }

        // A proxy that vanishes during negotiation must not receive the destination.
        static void CheckLostOwner(TcpListener server)
        {
            int present=1;
            using (var relay=new Relay(Port(server),n=>n,n=>{}))
            using (var client=new TcpClient())
            {
                relay.AllowConnect=()=>Volatile.Read(ref present)==1;
                var browser=Connect(client,relay.Start());
                Send(browser,5,1,0);
                Check(Read(browser,2).SequenceEqual(new byte[] {5,0}),"SOCKS method");
                Send(browser,DomainRequest());
                Check(SpinWait.SpinUntil(server.Pending, TimeoutMs),"Missing upstream");
                using(var proxy=server.AcceptTcpClient())
                {
                    proxy.ReceiveTimeout=proxy.SendTimeout=TimeoutMs;
                    var stream=proxy.GetStream();
                    Check(Read(stream,3).SequenceEqual(new byte[] {5,1,0}),"Unexpected greeting");
                    Volatile.Write(ref present,0);
                    Send(stream,5,0);
                    Check(Read(browser,10)[1]==2,"Policy change ignored");
                    ExpectEnd(stream);
                }
            }
        }

        static void CheckSharedLimit(TcpListener server)
        {
            var budget = new Budget(2);
            using (var relay = new Relay(Port(server), budget.Reserve, budget.Refund))
            using (var client1 = new TcpClient())
            using (var client2 = new TcpClient())
            {
                int port = relay.Start();
                var browser1 = Connect(client1, port);
                var browser2 = Connect(client2, port);
                var ipv6 = new byte[22];
                ipv6[0] = 5; ipv6[1] = 1; ipv6[3] = 4;
                ipv6[19] = 1; ipv6[21] = 80;
                using (var peer1 = Handshake(browser1, server, ipv6, 0))
                using (var peer2 = Handshake(browser2, server, DomainRequest(), 0))
                {
                    Send(browser1, 80, 81);
                    Check(Read(peer1.GetStream(), 2).SequenceEqual(new byte[] { 80, 81 }), "Exact limit");
                    Send(peer2.GetStream(), 82);
                    ExpectEnd(browser2);
                    Check(budget.Remaining == 0, "Shared limit");
                }
            }
        }

        public static int Main()
        {
            var first = new TcpListener(IPAddress.Loopback, 0);
            var second = new TcpListener(IPAddress.Loopback, 0);
            try
            {
                first.Start();
                second.Start();
                CheckDisposal(first);
                CheckLimit(second);
                Check(!first.Pending(), "Request reached previous proxy");
                CheckRejection(second, first);
                CheckUnsupported(first);
                CheckLostOwner(first);
                CheckSharedLimit(second);
                Console.WriteLine("PASS: SOCKS5 domains, IPv4/IPv6, disposal, switch, shared quota, no UDP or fallback");
                return 0;
            }
            catch (Exception error) { Console.Error.WriteLine(error); return 1; }
            finally { first.Stop(); second.Stop(); }
        }
    }
}
