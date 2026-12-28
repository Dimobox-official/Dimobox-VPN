using System;
using System.ComponentModel;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Net;
using System.Net.Sockets;
using System.Runtime.InteropServices;
using System.Text.RegularExpressions;
using System.Threading;
using Microsoft.Win32.SafeHandles;

namespace DimoboxLink
{
    internal sealed class SshRoute : IDisposable
    {
        private readonly object gate = new object();
        private Process child;
        private SafeFileHandle job;
        private bool disposed;
        private int boundPort;

        private static string SshExe
        {
            get
            {
                string system = Environment.Is64BitOperatingSystem && !Environment.Is64BitProcess
                    ? Path.Combine(Path.GetDirectoryName(Environment.SystemDirectory), "Sysnative")
                    : Environment.SystemDirectory;
                return Path.Combine(system, "OpenSSH", "ssh.exe");
            }
        }

        internal static bool Supported { get { return File.Exists(SshExe); } }
        internal bool Running
        {
            get
            {
                lock (gate) return boundPort != 0 && child != null && !child.HasExited;
            }
        }

        private static bool ValidTarget(string target)
        {
            if (string.IsNullOrEmpty(target) || target.Length > 318 ||
                !Regex.IsMatch(target, @"\A[A-Za-z0-9_][A-Za-z0-9_.-]{0,63}@[A-Za-z0-9.-]{1,253}\z"))
                return false;
            string host = target.Substring(target.IndexOf('@') + 1);
            foreach (string label in host.Split('.'))
                if (label.Length == 0 || label.Length > 63 || label[0] == '-' ||
                    label[label.Length - 1] == '-') return false;
            IPAddress ip;
            if (IPAddress.TryParse(host, out ip))
                return ip.AddressFamily == AddressFamily.InterNetwork && ip.ToString() == host;
            return !Regex.IsMatch(host, @"\A[0-9.]+\z");
        }

        private static int PickPort()
        {
            var listener = new TcpListener(IPAddress.Loopback, 0);
            try
            {
                listener.ExclusiveAddressUse = true;
                listener.Start();
                return ((IPEndPoint)listener.LocalEndpoint).Port;
            }
            finally { listener.Stop(); }
        }

        private static ProcessStartInfo Options(int port, string target)
        {
            // Use no user or global SSH config. Authentication and host trust must
            // already exist. Never run a shell, prompt, or forward an agent.
            string args = "-F none -4 -n -N -T -a -x -p 22 -o BatchMode=yes " +
                "-o StrictHostKeyChecking=yes -o UpdateHostKeys=no -o VerifyHostKeyDNS=no " +
                "-o ExitOnForwardFailure=yes -o ConnectionAttempts=1 -o ConnectTimeout=8 " +
                "-o PreferredAuthentications=publickey -o PermitLocalCommand=no " +
                "-o ServerAliveInterval=20 -o ServerAliveCountMax=3 -o LogLevel=QUIET " +
                "-D 127.0.0.1:" + port.ToString(CultureInfo.InvariantCulture) + " -- " + target;
            var start = new ProcessStartInfo(SshExe, args)
            {
                UseShellExecute = false,
                CreateNoWindow = true,
                WindowStyle = ProcessWindowStyle.Hidden,
                WorkingDirectory = Path.GetDirectoryName(SshExe)
            };
            start.EnvironmentVariables["SSH_ASKPASS_REQUIRE"] = "never";
            start.EnvironmentVariables.Remove("SSH_ASKPASS");
            start.EnvironmentVariables.Remove("SSH_SK_PROVIDER");
            return start;
        }

        internal int Start(string target)
        {
            if (!ValidTarget(target))
                throw new InvalidOperationException("Введите логин и адрес в формате user@host без номера порта.");
            if (!Supported)
                throw new InvalidOperationException("Установите компонент Windows «Клиент OpenSSH».");

            var clock = Stopwatch.StartNew();
            const string failed = "Проверьте доступ к SSH на порту 22, доверенный ключ сервера и ключ входа.";
            lock (gate)
            {
                if (disposed || child != null)
                    throw new InvalidOperationException("Создайте новое подключение SSH.");
                try
                {
                    int port = PickPort();
                    job = CreateKillJob();
                    child = Process.Start(Options(port, target));
                    if (child == null || !AssignProcessToJobObject(job, child.Handle))
                        throw new Win32Exception();
                    while (clock.ElapsedMilliseconds < 10500)
                    {
                        if (child.HasExited) break;
                        if (Endpoints.OwnedBy(port, child.Id) && Endpoints.IsSocks(port) &&
                            !child.HasExited && Endpoints.OwnedBy(port, child.Id))
                        {
                            boundPort = port;
                            return port;
                        }
                        // Permit cancellation while waiting for authentication.
                        Monitor.Wait(gate, 100);
                        if (disposed) throw new InvalidOperationException();
                    }
                }
                catch (Exception ex)
                {
                    Dispose();
                    throw new InvalidOperationException(failed, ex);
                }
                Dispose();
                throw new InvalidOperationException(failed);
            }
        }

        public void Dispose()
        {
            lock (gate)
            {
                if (disposed) return;
                disposed = true;
                boundPort = 0;
                Monitor.PulseAll(gate);
                if (job != null) job.Dispose();
                if (child == null) return;
                // Also handle failure to assign a just-created process to the job.
                try { if (!child.HasExited) child.Kill(); }
                catch (InvalidOperationException) { }
                catch (Win32Exception) { }
                finally { child.Dispose(); child = null; }
            }
        }

        // A non-inheritable Windows job closes the tunnel even on application crash.
        [StructLayout(LayoutKind.Sequential)]
        private struct BasicLimits
        {
            internal long ProcessTime, JobTime;
            internal uint Flags;
            internal UIntPtr MinWorkingSet, MaxWorkingSet;
            internal uint ProcessLimit;
            internal UIntPtr Affinity;
            internal uint Priority, Scheduling;
        }

        [StructLayout(LayoutKind.Sequential)]
        private struct ExtendedLimits
        {
            internal BasicLimits Basic;
            internal ulong ReadOps, WriteOps, OtherOps, ReadBytes, WriteBytes, OtherBytes;
            internal UIntPtr ProcessMemory, JobMemory, PeakProcessMemory, PeakJobMemory;
        }

        [DllImport("kernel32.dll", EntryPoint = "CreateJobObjectW", SetLastError = true)]
        private static extern SafeFileHandle CreateJobObject(IntPtr attributes, IntPtr name);
        [DllImport("kernel32.dll", SetLastError = true)]
        private static extern bool SetInformationJobObject(SafeFileHandle jobHandle, int infoClass,
            ref ExtendedLimits limits, int length);
        [DllImport("kernel32.dll", SetLastError = true)]
        private static extern bool AssignProcessToJobObject(SafeFileHandle jobHandle, IntPtr process);

        private static SafeFileHandle CreateKillJob()
        {
            const int ExtendedLimitInformation = 9;
            const uint KillOnJobClose = 0x2000;
            var limits = new ExtendedLimits();
            limits.Basic.Flags = KillOnJobClose;
            SafeFileHandle result = CreateJobObject(IntPtr.Zero, IntPtr.Zero);
            if (!result.IsInvalid && SetInformationJobObject(result, ExtendedLimitInformation,
                ref limits, Marshal.SizeOf(typeof(ExtendedLimits)))) return result;
            int error = Marshal.GetLastWin32Error();
            result.Dispose();
            throw new Win32Exception(error);
        }
    }
}
