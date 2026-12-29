using System;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
using System.Text;
using System.Diagnostics;
using System.Threading;
namespace DimoboxLink
{
    internal static class Checks
    {
        static void Assert(bool test) { if (!test) throw new Exception("Test failed"); }
        static int Main(string[] args)
        {
            Console.OutputEncoding = Encoding.UTF8;
            Assert(Session.ParseLocation("ip=test\nloc=DE\ncolo=FRA\n").Contains("DE"));
            Assert(!Session.ParseLocation("ip=test\nloc=DE\ncolo=FRA\n").Contains("test"));
            Assert(!Session.ParseLocation("loc=XX\ncolo=FRA").StartsWith("Проверка"));
            var dir = Path.Combine(Path.GetTempPath(), "LinkTest" + Guid.NewGuid().ToString("N"));
            DateTime now = new DateTime(2026,12,31);
            string file = Path.Combine(dir, "month");
            var b = new Budget(file, () => now);
            b.Configure(1,true);
            Parallel.For(0,2000,i=>b.Reserve(1000000));
            Assert(b.Full && b.Used == Budget.GB && b.Reserve(1) == 0);
            b.Refund(8);
            Assert(b.Reserve(16) == 8);
            b.Save();
            b = new Budget(file, () => now);
            Assert(b.Full);
            now = now.AddDays(1);
            Assert(b.Reserve(32) == 32);
            b.Save();
            Assert(new Budget(file,()=>now).Used == 32);
            b.Configure(1,false);
            Assert(b.Reserve(1000000000) == 1000000000 && !b.Full);
            b.Save();
            Console.WriteLine("OK concurrent cap, refund, persistence, rollover, warning mode");
            if(args.Length > 0) {
                var tun = TunRoute.List().FirstOrDefault(t => t.Name=="quattro-tun");
                bool viaTun = args.Contains("tun");
                if (viaTun && tun == null) return 1;
                string kind=args.Contains("wifi")?"wifi":args.Contains("wifiq")?"wifiq":
                    args.Contains("warp")?"warp":args.Contains("sidewarp")?"sidewarp":viaTun?"tun":"auto";
                string source=viaTun ? tun.Id : "";
                if(kind=="wifi" || kind=="wifiq") b=new Budget(file,()=>now,true);
                using (var s = new Session(kind, source, b))
                {
                    try { s.Start(); } catch(InvalidOperationException ex) {Console.WriteLine(ex.Message);return 5;}
                    Console.WriteLine(s.Name+" "+s.Detail);
                    long before = b.Used;
                    var check = args.Contains("geo") ? s.WarpCheck(true) : s.Check(args.Contains("speed"));
                    Console.WriteLine(s.Router.Summary);
                    Console.WriteLine(check);
                    Console.WriteLine("Bytes through relay {0}, failed {1}", b.Used-before,s.Router.Failed);
                    if (args.Contains("edge"))
                    {
                        before = b.Used;
                        long received = s.Router.Down;
                        // Edge may hand off to another process and close stdout.
                        // Keep the proxy alive until the browser has actually rendered.
                        var png=Path.Combine(dir,"edge.png");
                        var start = new ProcessStartInfo(Session.Edge(), s.BrowserArgs() +
                          " --headless=new --disable-gpu --timeout=15000 --screenshot=\"" + png + "\" " + Session.TestUrl)
                        { UseShellExecute=false, CreateNoWindow=true, RedirectStandardOutput=true, RedirectStandardError=true };
                        using(var p = Process.Start(start))
                        {
                            p.BeginOutputReadLine();
                            p.BeginErrorReadLine();
                            var timer=Stopwatch.StartNew();
                            while(timer.ElapsedMilliseconds<90000 && (!File.Exists(png) || new FileInfo(png).Length<1000))
                                Thread.Sleep(150);
                            if(!p.WaitForExit(4000)){try{p.Kill();}catch{} return 3;}
                            bool success=p.ExitCode==0 && File.Exists(png) && new FileInfo(png).Length>=1000 &&
                                s.Router.Down-received>1000 && b.Used>before && s.Available();
                            Console.WriteLine("Edge rendered and passed data: {0}, bytes {1}, exit {2}, rejected {3}, available {4}, image {5}",
                                success,b.Used-before,p.ExitCode,s.Router.Failed,s.Available(),File.Exists(png));
                            if (File.Exists(png))
                            {
                                if (args.Contains("preview")) File.Copy(png,Path.Combine(AppDomain.CurrentDomain.BaseDirectory,
                                    "edge-"+kind+".png"),true);
                                File.Delete(png);
                            }
                            if (!success) return 4;
                        }
                    }
                    if((!args.Contains("speed") && !check.StartsWith("Проверка пройдена")) ||
                        before == b.Used || !s.Available()) return 2;
                }
            }
            File.Delete(file); Directory.Delete(dir);
            return 0;
        }
    }
}
