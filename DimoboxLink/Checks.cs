using System;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
using System.Text;
using System.Diagnostics;
namespace DimoboxLink
{
    internal static class Checks
    {
        static void Assert(bool test) { if (!test) throw new Exception("Test failed"); }
        static int Main(string[] args)
        {
            Console.OutputEncoding = Encoding.UTF8;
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
                string kind=args.Contains("warp")?"warp":args.Contains("sidewarp")?"sidewarp":viaTun?"tun":"auto";
                using (var s = new Session(kind, viaTun ? tun.Id : "", b))
                {
                    try { s.Start(); } catch(InvalidOperationException ex) {Console.WriteLine(ex.Message);return 5;}
                    Console.WriteLine(s.Name+" "+s.Detail);
                    long before = b.Used;
                    var check = s.Check(args.Contains("speed"));
                    Console.WriteLine(check);
                    Console.WriteLine("Bytes through relay {0}, failed {1}", b.Used-before,s.Router.Failed);
                    if (args.Contains("edge"))
                    {
                        before = b.Used;
                        var start = new ProcessStartInfo(Session.Edge(), s.BrowserArgs() +
                          " --headless=new --disable-gpu --dump-dom https://example.org/")
                        { UseShellExecute=false, CreateNoWindow=true, RedirectStandardOutput=true };
                        using(var p = Process.Start(start))
                        {
                            var output = p.StandardOutput.ReadToEndAsync();
                            if(!p.WaitForExit(48000)){try{p.Kill();}catch{} return 3;}
                            bool success = output.Wait(3000) && output.Result.Contains("Example Domain") && b.Used > before;
                            Console.WriteLine("Edge pass: {0}, bytes {1}",success,b.Used-before);
                            if (!success) return 4;
                        }
                    }
                    if((!args.Contains("speed") && !check.StartsWith("Проверка пройдена")) || before == b.Used) return 2;
                }
            }
            File.Delete(file); Directory.Delete(dir);
            return 0;
        }
    }
}
