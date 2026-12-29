using System;
using System.Collections.Generic;
using System.IO;
using System.Net;
using System.Net.Sockets;
using System.Threading;
using System.Threading.Tasks;

namespace DimoboxLink
{
    // A single, immutable upstream per listener. The budget callbacks can be
    // called concurrently and account for payload in both directions.
    internal sealed class Relay : IDisposable
    {
        private const int MaxSessions = 128;
        private const int HandshakeMs = 15000;
        private readonly object gate = new object();
        private readonly HashSet<Pair> pairs = new HashSet<Pair>();
        private readonly int upstreamPort;
        private readonly Func<int, int> reserve;
        private readonly Action<int> refund;
        private TcpListener listener;
        private bool disposed;
        private long failed;
        private long up, down, web, tls, other;
        internal long Up { get { return Interlocked.Read(ref up); } }
        internal long Down { get { return Interlocked.Read(ref down); } }
        internal string Summary {
            get { return string.Format("Получено {0:N0} Б   ·   Отправлено {1:N0} Б\nTCP по портам назначения    443 — {2}    80 — {3}    Прочие — {4}",
                Down, Up, Interlocked.Read(ref tls), Interlocked.Read(ref web), Interlocked.Read(ref other)); }
        }
        // Set only before Start. An adapter route replaces the local SOCKS
        // upstream completely. Never retry a failed route in another mode.
        internal Func<Socket, byte[], Task<byte[]>> AdapterConnect;
        internal Func<bool> AllowConnect;

        internal Relay(int upstreamPort, Func<int, int> reserve, Action<int> refund)
        {
            if (upstreamPort < 1 || upstreamPort > 65535)
                throw new ArgumentOutOfRangeException("upstreamPort");
            if (reserve == null) throw new ArgumentNullException("reserve");
            if (refund == null) throw new ArgumentNullException("refund");
            this.upstreamPort = upstreamPort;
            this.reserve = reserve;
            this.refund = refund;
        }

        internal int Active { get { lock (gate) return pairs.Count; } }
        internal long Failed { get { return Interlocked.Read(ref failed); } }

        internal int Start()
        {
            lock (gate)
            {
                if (disposed) throw new ObjectDisposedException("Relay");
                if (listener != null) throw new InvalidOperationException("Relay already started.");
                var server = new TcpListener(IPAddress.Loopback, 0);
                try
                {
                    server.ExclusiveAddressUse = true;
                    server.Start(MaxSessions);
                    int port = ((IPEndPoint)server.LocalEndpoint).Port;
                    if (port == upstreamPort) throw new SocketException((int)SocketError.AddressAlreadyInUse);
                    listener = server;
                    Task.Run((Func<Task>)AcceptAsync);
                    return port;
                }
                catch
                {
                    server.Stop();
                    listener = null;
                    throw;
                }
            }
        }

        public void Dispose()
        {
            Pair[] closing;
            lock (gate)
            {
                if (disposed) return;
                disposed = true;
                closing = new Pair[pairs.Count];
                pairs.CopyTo(closing);
                pairs.Clear();
            }
            if (listener != null) listener.Stop();
            foreach (Pair pair in closing) pair.Close();
        }

        private sealed class Pair
        {
            internal readonly Socket Browser;
            internal readonly Socket Upstream;
            private int closed;

            internal Pair(Socket browser)
            {
                Browser = browser;
                Upstream = new Socket(AddressFamily.InterNetwork, SocketType.Stream, ProtocolType.Tcp);
            }

            internal void Close()
            {
                if (Interlocked.Exchange(ref closed, 1) != 0) return;
                // Signal EOF before disposing outstanding receives. Closing alone
                // can reset a peer before the last permitted write is delivered.
                StopSocket(Browser);
                StopSocket(Upstream);
            }

            private static void StopSocket(Socket socket)
            {
                try { socket.Shutdown(SocketShutdown.Both); }
                catch (SocketException) { }
                catch (ObjectDisposedException) { }
                finally { socket.Close(); }
            }
        }

        private async Task AcceptAsync()
        {
            while (true)
            {
                Socket incoming = null;
                try
                {
                    incoming = await listener.AcceptSocketAsync().ConfigureAwait(false);
                    lock (gate)
                    {
                        if (disposed) return;
                        if (pairs.Count >= MaxSessions)
                        {
                            Interlocked.Increment(ref failed);
                            continue;
                        }
                        var pair = new Pair(incoming);
                        pairs.Add(pair);
                        incoming = null; // Ownership passes to the worker.
                        Dispatch(pair);
                    }
                    continue;
                }
                catch (Exception)
                {
                    lock (gate) if (disposed) return;
                    Interlocked.Increment(ref failed);
                }
                finally {
                    if (incoming != null) {
                        try { incoming.Shutdown(SocketShutdown.Both); }
                        catch (SocketException) { }
                        finally { incoming.Close(); }
                    }
                }
                await Task.Delay(150).ConfigureAwait(false);
            }
        }

        private void Dispatch(Pair pair)
        {
            Task.Run(() => ServeAsync(pair));
        }

        private async Task ServeAsync(Pair pair)
        {
            bool connected = false;
            try
            {
                pair.Browser.NoDelay = pair.Upstream.NoDelay = true;
                using (var deadline = new CancellationTokenSource(HandshakeMs))
                using (deadline.Token.Register(pair.Close))
                {
                    connected = await HandshakeAsync(pair).ConfigureAwait(false);
                    if (!connected) return;
                }

                Task upload = PumpAsync(pair, pair.Browser, pair.Upstream);
                Task download = PumpAsync(pair, pair.Upstream, pair.Browser);
                Task finished = await Task.WhenAny(upload, download).ConfigureAwait(false);
                if (finished.IsFaulted || finished.IsCanceled) pair.Close();
                // Allow a normal FIN in one direction while the other drains.
                using (var drain = new CancellationTokenSource(30000))
                using (drain.Token.Register(pair.Close))
                    await Task.WhenAll(upload, download).ConfigureAwait(false);
            }
            catch (Exception)
            {
                // Browser cancellation and transport failures close this pair only.
                // No retry, direct connection or destination log.
            }
            finally
            {
                pair.Close();
                lock (gate)
                {
                    if (!disposed && !connected) Interlocked.Increment(ref failed);
                    pairs.Remove(pair);
                }
            }
        }

        private static async Task ReadAllAsync(Socket from, byte[] buffer, int offset, int count)
        {
            while (count > 0)
            {
                int n = await from.ReceiveAsync(new ArraySegment<byte>(buffer, offset, count),
                    SocketFlags.None).ConfigureAwait(false);
                if (n <= 0) throw new EndOfStreamException();
                offset += n;
                count -= n;
            }
        }

        private static async Task SendAllAsync(Socket to, byte[] bytes)
        {
            int offset = 0;
            while (offset < bytes.Length)
            {
                int n = await to.SendAsync(new ArraySegment<byte>(bytes, offset, bytes.Length - offset),
                    SocketFlags.None).ConfigureAwait(false);
                if (n <= 0) throw new EndOfStreamException();
                offset += n;
            }
        }

        // Preserve the wire address, including domain names. Never resolve it here.
        private static async Task<byte[]> ReadAddressAsync(Socket source, byte[] header)
        {
            int length;
            int offset = 4;
            if (header[3] == 1) length = 4;
            else if (header[3] == 4) length = 16;
            else if (header[3] == 3)
            {
                var size = new byte[1];
                await ReadAllAsync(source, size, 0, 1).ConfigureAwait(false);
                if (size[0] == 0) throw new InvalidDataException();
                length = size[0];
                offset++;
            }
            else throw new InvalidDataException();
            byte[] message = new byte[offset + length + 2];
            Buffer.BlockCopy(header, 0, message, 0, 4);
            if (offset == 5) message[4] = (byte)length;
            await ReadAllAsync(source, message, offset, length + 2).ConfigureAwait(false);
            return message;
        }

        private static byte[] Failure(byte code)
        {
            return new byte[] { 5, code, 0, 1, 0, 0, 0, 0, 0, 0 };
        }

        private async Task<bool> HandshakeAsync(Pair pair)
        {
            Socket browser = pair.Browser;
            var hello = new byte[2];
            await ReadAllAsync(browser, hello, 0, 2).ConfigureAwait(false);
            if (hello[0] != 5) return false;
            var methods = new byte[hello[1]];
            await ReadAllAsync(browser, methods, 0, methods.Length).ConfigureAwait(false);
            bool allowed = Array.IndexOf(methods, (byte)0) >= 0;
            await SendAllAsync(browser, new byte[] { 5, (byte)(allowed ? 0 : 255) }).ConfigureAwait(false);
            if (!allowed) return false;

            var header = new byte[4];
            await ReadAllAsync(browser, header, 0, 4).ConfigureAwait(false);
            byte[] reply;
            if (header[0] != 5 || header[2] != 0) reply = Failure(1);
            else if (header[1] != 1) reply = Failure(7); // CONNECT only
            else if (header[3] != 1 && header[3] != 3 && header[3] != 4) reply = Failure(8);
            else
            {
                var request = await ReadAddressAsync(browser, header).ConfigureAwait(false);
                try { reply = await ExchangeAsync(pair.Upstream, request).ConfigureAwait(false); }
                catch (SocketException) { reply = Failure(5); }
                catch (IOException) { reply = Failure(1); }
                catch (InvalidDataException) { reply = Failure(1); }
                if (reply[1] == 0) {
                    int port = request[request.Length-2]*256 + request[request.Length-1];
                    if (port == 443) Interlocked.Increment(ref tls);
                    else if (port == 80) Interlocked.Increment(ref web);
                    else Interlocked.Increment(ref other);
                }
            }
            await SendAllAsync(browser, reply).ConfigureAwait(false);
            return reply[1] == 0;
        }

        private async Task<byte[]> ExchangeAsync(Socket upstream, byte[] request)
        {
            if (AllowConnect != null && !AllowConnect()) return Failure(2);
            if (AdapterConnect != null)
                return await AdapterConnect(upstream, request).ConfigureAwait(false);
            await upstream.ConnectAsync(IPAddress.Loopback, upstreamPort).ConfigureAwait(false);
            if (AllowConnect != null && !AllowConnect()) return Failure(2);
            await SendAllAsync(upstream, new byte[] { 5, 1, 0 }).ConfigureAwait(false);
            var header = new byte[4];
            await ReadAllAsync(upstream, header, 0, 2).ConfigureAwait(false);
            if (header[0] != 5 || header[1] != 0) return Failure(1);
            if (AllowConnect != null && !AllowConnect()) return Failure(2);
            await SendAllAsync(upstream, request).ConfigureAwait(false);
            await ReadAllAsync(upstream, header, 0, 4).ConfigureAwait(false);
            if (header[0] != 5 || header[2] != 0 || header[1] > 8) return Failure(1);
            if (header[1] != 0) return Failure(header[1]);
            return await ReadAddressAsync(upstream, header).ConfigureAwait(false);
        }

        private async Task PumpAsync(Pair pair, Socket source, Socket target)
        {
            var buffer = new byte[32768];
            while (true)
            {
                int count = await source.ReceiveAsync(new ArraySegment<byte>(buffer),
                    SocketFlags.None).ConfigureAwait(false);
                if (count == 0)
                {
                    target.Shutdown(SocketShutdown.Send);
                    return;
                }

                int offset = 0;
                while (offset < count)
                {
                    int requested = count - offset;
                    int allowed = reserve(requested);
                    if (allowed <= 0 || allowed > requested) { pair.Close(); return; }
                    int sent = 0;
                    try
                    {
                        sent = await target.SendAsync(new ArraySegment<byte>(buffer, offset, allowed),
                            SocketFlags.None).ConfigureAwait(false);
                        if (source == pair.Browser) Interlocked.Add(ref up, sent);
                        else Interlocked.Add(ref down, sent);
                    }
                    finally
                    {
                        if (sent < allowed) refund(allowed - sent);
                    }
                    if (sent <= 0 || (allowed < requested && sent == allowed))
                    {
                        pair.Close();
                        return;
                    }
                    offset += sent;
                }
            }
        }
    }
}
