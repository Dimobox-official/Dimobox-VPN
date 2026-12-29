using System;
using System.IO;
using System.Text;
using System.Globalization;

namespace DimoboxLink
{
    internal sealed class Budget
    {
        internal const long GB = 1000000000L;
        readonly string file;
        readonly object gate = new object();
        readonly Func<DateTime> clock;
        int month;
        long used, committed, ceiling = 45 * GB;
        bool hard = true, failed;

        internal readonly bool CountOnly;
        internal Budget(string path, Func<DateTime> now, bool countOnly = false)
        {
            file = path;
            clock = now;
            CountOnly = countOnly;
            hard = !countOnly;
            month = Period();
            Directory.CreateDirectory(Path.GetDirectoryName(file));
            if (File.Exists(file))
            {
                string[] fields = File.ReadAllText(file).Trim().Split('|');
                if (fields.Length != 4 || !int.TryParse(fields[0], out month) ||
                    !long.TryParse(fields[1], out used) || used < 0 ||
                    !long.TryParse(fields[2], out ceiling) || ceiling < GB ||
                    ceiling > GB * 99999 || !bool.TryParse(fields[3], out hard))
                    throw new InvalidDataException("Проверьте файл счётчика.");
                if (countOnly) hard = false;
                committed = used;
                Advance();
            }
            else Write(0);
        }

        int Period() { DateTime t = clock(); return t.Year * 100 + t.Month; }
        void Advance()
        {
            int p = Period();
            if (p <= month) return;
            month = p;
            used = 0;
            Write(0);
        }

        // Reserve ahead on disk so an unexpected process termination cannot
        // silently erase the last interval. Graceful stops reclaim the residue.
        void Write(long max)
        {
            try
            {
                string s = string.Format(CultureInfo.InvariantCulture, "{0}|{1}|{2}|{3}", month, max, ceiling, hard);
                string temp = file + ".new";
                byte[] bytes = Encoding.ASCII.GetBytes(s);
                using (var f = new FileStream(temp, FileMode.Create, FileAccess.Write, FileShare.None))
                {
                    f.Write(bytes, 0, bytes.Length);
                    f.Flush(true);
                }
                if (File.Exists(file)) File.Replace(temp, file, null);
                else File.Move(temp, file);
                committed = max;
            }
            catch (Exception) { failed = true; throw; }
        }

        internal int Reserve(int n)
        {
            lock (gate)
            {
                if (failed || n <= 0) return 0;
                try
                {
                    Advance();
                    long left = hard ? Math.Max(0, ceiling - used) : long.MaxValue - used;
                    int count = (int)Math.Min(n, left);
                    if (count > 0 && used + count > committed)
                    {
                        long ahead = Math.Max(4 * 1024 * 1024, count);
                        Write(used + Math.Min(ahead, left));
                    }
                    used += count;
                    return count;
                }
                catch (Exception) { failed = true; return 0; }
            }
        }
        internal void Refund(int n)
        {
            lock (gate) if (n > 0) used = Math.Max(0, used - n);
        }
        internal void Save()
        {
            lock (gate) if (!failed && committed != used) Write(used);
        }
        internal void Configure(int gigabytes, bool stop)
        {
            if (CountOnly) throw new InvalidOperationException("У счётчика Wi-Fi нет порога.");
            if (gigabytes < 1 || gigabytes > 99999) throw new ArgumentOutOfRangeException();
            lock (gate) { ceiling = GB * gigabytes; hard = stop; Write(used); }
        }
        internal void Tick() { lock (gate) if (!failed) Advance(); }
        internal long Used { get { lock (gate) return used; } }
        internal long Limit { get { lock (gate) return ceiling; } }
        internal bool Hard { get { lock (gate) return hard; } }
        internal bool Failed { get { lock (gate) return failed; } }
        internal bool Full { get { lock (gate) return failed || (hard && used >= ceiling); } }
    }
}
