// Standalone C# 5 benchmark. Only the two loopback TCP connections are timed.
// Build with csc /optimize+ /platform:x64 Relay.cs Benchmark.cs /main:DimoboxLink.Benchmark
using System;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Net;
using System.Net.Sockets;
using System.Threading;
using System.Threading.Tasks;

namespace DimoboxLink
{
    internal static class Benchmark
    {
        const int Bytes = 128 * 1024 * 1024;
        const int Chunk = 128 * 1024;
        const int TimeoutMs = 15000;
        static long charged;

        static void Configure(TcpClient client)
        {
            client.NoDelay = true;
            client.SendTimeout = client.ReceiveTimeout = TimeoutMs;
        }

        static void ReadExactly(NetworkStream stream, byte[] destination)
        {
            int position = 0;
            while (position < destination.Length)
            {
                int n = stream.Read(destination, position, Math.Min(destination.Length - position, Chunk));
                if (n <= 0) throw new EndOfStreamException();
                position += n;
            }
        }

        static void Check(byte[] expected, byte[] actual)
        {
            for (int i = 0; i < expected.Length; i++)
                if (expected[i] != actual[i]) throw new InvalidDataException("Mismatch at offset " + i);
        }

        static void Exchange(NetworkStream from, NetworkStream to, params byte[] message)
        {
            var received = new byte[message.Length];
            from.Write(message, 0, message.Length);
            ReadExactly(to, received);
            Check(message, received);
        }

        static double Transfer(NetworkStream sender, NetworkStream receiver, byte[] payload, byte[] received)
        {
            long before = Interlocked.Read(ref charged);
            using (var ready = new ManualResetEventSlim())
            {
                Task reading = Task.Run(() =>
                {
                    ready.Set();
                    ReadExactly(receiver, received);
                });
                if (!ready.Wait(TimeoutMs)) throw new TimeoutException("Receiver");
                var clock = Stopwatch.StartNew();
                for (int offset = 0; offset < payload.Length; offset += Chunk)
                    sender.Write(payload, offset, Math.Min(Chunk, payload.Length - offset));
                reading.GetAwaiter().GetResult();
                clock.Stop();
                Check(payload, received);
                if (Interlocked.Read(ref charged) - before != payload.Length)
                    throw new InvalidDataException("Incorrect charged byte count");
                return clock.Elapsed.TotalSeconds;
            }
        }

        static void Measure(string direction, NetworkStream sender, NetworkStream receiver,
                            byte[] payload, byte[] received)
        {
            var rates = new double[3];
            for (int i = 0; i <= rates.Length; i++)
            {
                payload[i] ^= 0x5a;
                double seconds = Transfer(sender, receiver, payload, received);
                double rate = payload.Length * 8.0 / seconds / 1000000.0;
                Console.WriteLine("{0} {1}: {2:F3} ms, {3:F2} MiB/s, {4:F2} Mbit/s, {5} bytes verified",
                    direction, i == 0 ? "warm-up" : "run " + i, seconds * 1000, 128.0 / seconds, rate, payload.Length);
                if (i > 0) rates[i - 1] = rate;
            }
            Array.Sort(rates);
            Console.WriteLine("{0} median: {1:F2} Mbit/s", direction, rates[1]);
        }

        static void Run(TcpListener server)
        {
            int port = ((IPEndPoint)server.LocalEndpoint).Port;
            var payload = new byte[Bytes];
            var received = new byte[Bytes];
            new Random(7283).NextBytes(payload);
            using (var relay = new Relay(port, n => { Interlocked.Add(ref charged, n); return n; },
                                        n => Interlocked.Add(ref charged, -n)))
            using (var client = new TcpClient())
            {
                client.Connect(IPAddress.Loopback, relay.Start());
                Configure(client);
                var browser = client.GetStream();
                browser.Write(new byte[] { 5, 1, 0 }, 0, 3);
                var hello = new byte[2];
                ReadExactly(browser, hello);
                Check(new byte[] { 5, 0 }, hello);
                // This destination is only echoed in the fake SOCKS5 handshake.
                var request = new byte[] { 5, 1, 0, 1, 127, 0, 0, 1, 1, 187 };
                browser.Write(request, 0, request.Length);
                if (!SpinWait.SpinUntil(server.Pending, TimeoutMs)) throw new TimeoutException("SOCKS5");
                using (var peer = server.AcceptTcpClient())
                {
                    Configure(peer);
                    var proxy = peer.GetStream();
                    var greeting = new byte[3];
                    ReadExactly(proxy, greeting);
                    Check(new byte[] { 5, 1, 0 }, greeting);
                    proxy.Write(new byte[] { 5, 0 }, 0, 2);
                    var destination = new byte[request.Length];
                    ReadExactly(proxy, destination);
                    Check(request, destination);
                    Exchange(proxy, browser, 5, 0, 0, 1, 127, 0, 0, 1, 0, 0);
                    if (Interlocked.Read(ref charged) != 0) throw new InvalidDataException("Charged handshake");
                    Measure("Download", proxy, browser, payload, received);
                    Measure("Upload", browser, proxy, payload, received);
                    client.Client.Shutdown(SocketShutdown.Send);
                    peer.Client.Shutdown(SocketShutdown.Send);
                    if (browser.ReadByte() != -1 || proxy.ReadByte() != -1)
                        throw new InvalidDataException("Trailing data");
                    if (!SpinWait.SpinUntil(() => relay.Active == 0, TimeoutMs) ||
                        relay.Failed != 0 || Interlocked.Read(ref charged) != 8L * Bytes)
                        throw new InvalidDataException("Final session accounting");
                    Console.WriteLine("PASS: {0} bytes including warm-ups, one TCP stream, loopback only.", charged);
                }
            }
        }

        public static int Main()
        {
            Thread.CurrentThread.CurrentCulture = CultureInfo.InvariantCulture;
            var server = new TcpListener(IPAddress.Loopback, 0);
            try { server.Start(); Run(server); return 0; }
            catch (Exception ex) { Console.Error.WriteLine(ex); return 1; }
            finally { server.Stop(); }
        }
    }
}
