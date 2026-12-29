using System;
using System.IO;
using System.Diagnostics;
using System.Threading;
using System.Globalization;
using System.Net;
using System.Net.Sockets;

namespace DimoboxLink
{
    internal sealed class Session : IDisposable
    {
        internal readonly string Mode, Value;
        internal string Name, Detail;
        internal int Port;
        internal Relay Router;
        internal SshRoute Ssh;
        internal TunRoute Tun;
        WifiWatch wifi;
        internal bool IsWifi { get { return Mode == "wifi" || Mode == "wifiq"; } }
        internal Func<bool> AcceptMetered { get; set; }
        int upstream, pid;
        string owner, profile;
        volatile bool closed;
        readonly Budget budget;

        internal Session(string kind, string value, Budget b)
        {
            Mode = kind;
            Value = value;
            budget = b;
        }

        internal bool Available()
        {
            if (closed) return false;
            if (IsWifi)
            {
                if (wifi == null || !wifi.Valid) return false;
                if (Mode == "wifi") return true;
            }
            if (Tun != null) return Tun.Running;
            if (Ssh != null && !Ssh.Running) return false;
            return pid != 0 && Endpoints.OwnedBy(upstream, pid);
        }

        internal void Start()
        {
            if (IsWifi != budget.CountOnly)
                throw new InvalidOperationException("Проверьте режим и счётчик Link.");
            if (budget.Full) throw new InvalidOperationException("Порог достигнут. Проверьте настройки счётчика.");
            if (IsWifi)
            {
                bool metered;
                string startingId = WifiNetwork.CurrentId(out metered);
                if (startingId.Length == 0) throw new InvalidOperationException(
                    "Не удалось определить одну активную сеть Wi-Fi. Проверьте подключение или выберите обычный режим.");
                if (metered && (AcceptMetered == null || !AcceptMetered()))
                    throw new InvalidOperationException("Передача по лимитной или неизвестной сети отменена.");
                if (closed) throw new ObjectDisposedException("Session");
                if (Mode == "wifiq")
                {
                    upstream = Endpoints.FindQuattro();
                    if (upstream == 0) throw new InvalidOperationException(
                        "Локальный SOCKS5 Quattro недоступен. Link остановлен. Другие маршруты не использовались.");
                    owner = "quattro-tunnel";
                    Name = "Wi-Fi через Quattro VPN";
                }
                else
                {
                    upstream = 1; // Unused: explicit Windows route, no local upstream.
                    Name = "Wi-Fi через Windows";
                }
                wifi = new WifiWatch(() => WifiNetwork.Matches(startingId,metered), () => {
                    var active = Router;
                    if (active != null) active.Dispose();
                });
            }
            else if (Mode == "warp")
            {
                upstream = Endpoints.FindWarp();
                owner = "warp-svc"; Name = "Cloudflare WARP";
                if(upstream == 0) throw new InvalidOperationException("Локальный SOCKS5 WARP не найден. Проверьте режим локального прокси и состояние WARP.");
            }
            else if (Mode == "sidewarp")
            {
                upstream = 10810;
                owner = "Dimobox VPN"; Name = "WARP в Dimobox VPN";
                if(!Endpoints.StillListening(upstream,owner) || !Endpoints.IsSocks(upstream))
                    throw new InvalidOperationException("WARP Dimobox не запущен. Включите его через «Сервисы» → «Локальные порты».");
            }
            else if (Mode == "dimobox")
            {
                upstream = Endpoints.FindDimobox();
                Name = owner = "Dimobox VPN";
                if(upstream == 0) throw new InvalidOperationException("Включите локальный прокси Dimobox VPN или укажите его порт вручную.");
            }
            else if (Mode == "auto")
            {
                upstream = Endpoints.FindVpn(out owner);
                if (upstream == 0 || !Endpoints.StillListening(upstream,owner))
                    throw new InvalidOperationException("Активный SOCKS5 не найден. Включите VPN и повторите или выберите его адаптер в настройках.");
                Name = owner == "quattro-tunnel" ? "Quattro VPN" : owner;
            }
            else if (Mode == "tun")
            {
                Tun = Array.Find(TunRoute.List(), n => n.Id == Value);
                if (Tun == null || !Tun.Running)
                    throw new InvalidOperationException("Адаптер недоступен. Проверьте VPN и выберите активный адаптер.");
                Name = Tun.Name;
                upstream = 1; // not used in adapter mode
            }
            else if (Mode == "ssh")
            {
                Ssh = new SshRoute();
                upstream = Ssh.Start(Value);
                Name = "Свой сервер SSH";
            }
            else if (Mode == "local")
            {
                if (!int.TryParse(Value, out upstream) || !Endpoints.IsSocks(upstream))
                    throw new InvalidOperationException("Локальный SOCKS5 не ответил. Проверьте номер порта в приложении VPN.");
                Name = "Локальный SOCKS5";
            }
            else throw new InvalidOperationException("Выберите способ подключения.");
            if (Tun == null && Mode != "wifi") pid = Endpoints.Owner(upstream);
            if (!Available() || (owner != null && !Endpoints.StillListening(upstream,owner)))
                throw new InvalidOperationException("Источник подключения сменился. Включите Link ещё раз.");
            Router = new Relay(upstream, budget.Reserve, budget.Refund);
            if (Tun != null) Router.AdapterConnect = Tun.ConnectAsync;
            Router.AllowConnect = () => !budget.Full && Available();
            if (Mode == "wifi") Router.AdapterConnect = new SystemRoute(Router.AllowConnect).ConnectAsync;
            if (!Available()) throw new InvalidOperationException("Сеть изменилась во время запуска. Повторите проверку.");
            Port = Router.Start();
            Detail = "SOCKS5 Link   127.0.0.1:" + Port + (Mode == "wifi" ? "   ·   сеть Windows" :
                Tun != null ? "   ·   IPv4" : "   ·   порт VPN " + upstream);
        }

        internal static string Edge()
        {
            foreach (var dir in new[] { Environment.SpecialFolder.ProgramFilesX86, Environment.SpecialFolder.ProgramFiles })
            {
                var path = Path.Combine(Environment.GetFolderPath(dir), @"Microsoft\Edge\Application\msedge.exe");
                if (File.Exists(path)) return path;
            }
            throw new InvalidOperationException("Edge не найден. В другом браузере укажите адрес SOCKS5 Link.");
        }

        internal string BrowserArgs()
        {
            if (profile == null) profile = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
                @"DimoboxLink\Sessions", Guid.NewGuid().ToString("N"));
            return " --user-data-dir=\"" + profile + "\" --inprivate --no-first-run --no-default-browser-check" +
                " --disable-sync --disable-background-networking --disable-extensions --disable-quic" +
                " --force-webrtc-ip-handling-policy=disable_non_proxied_udp" +
                " --host-resolver-rules=\"MAP * ~NOTFOUND, EXCLUDE 127.0.0.1\"" +
                " --proxy-server=\"socks5://127.0.0.1:" + Port + "\" --proxy-bypass-list=\"<-loopback>\"";
        }

        internal void Browser()
        {
            if (!Available() || budget.Full) throw new InvalidOperationException("Сначала включите Link.");
            using (var p = Process.Start(new ProcessStartInfo(Edge(), BrowserArgs() + " --new-window about:blank") {UseShellExecute=false})) {}
        }

        internal static string ParseLocation(string trace)
        {
            string country = "", node = "";
            foreach (var raw in trace.Split('\n')) {
                var line = raw.Trim();
                if (System.Text.RegularExpressions.Regex.IsMatch(line, "^loc=[A-Z]{2}$")) country = line.Substring(4);
                if (System.Text.RegularExpressions.Regex.IsMatch(line, "^colo=[A-Z]{3}$")) node = line.Substring(5);
            }
            if (country == "" || country == "XX" || country == "T1") return "Страна выхода не определена.";
            return "Проверка пройдена. Страна выхода по данным Cloudflare — " + country +
                (node == "" ? "" : ". Узел Cloudflare — " + node) + ".";
        }

        internal string WarpCheck(bool location = false)
        {
            var args = "-q --silent --fail --connect-timeout 10 --max-time 18 --max-filesize 4096 --noproxy \"\" " +
                "--proxy socks5h://127.0.0.1:" + Port + " https://www.cloudflare.com/cdn-cgi/trace";
            var options = new ProcessStartInfo(Path.Combine(Environment.SystemDirectory,"curl.exe"),args)
            { UseShellExecute=false, CreateNoWindow=true, RedirectStandardOutput=true, RedirectStandardError=true };
            using (var p=Process.Start(options))
            {
                var result=p.StandardOutput.ReadToEndAsync();
                if (!p.WaitForExit(21000)) { try {p.Kill();}catch{} return "Нет ответа от Cloudflare."; }
                if(p.ExitCode==0 && result.Wait(1000)) {
                    if (location) return ParseLocation(result.Result);
                    foreach(var line in result.Result.Split('\n'))
                        if(line.Trim()=="warp=on" || line.Trim()=="warp=plus")
                            return "Проверка пройдена. Cloudflare подтвердил выход через WARP. Учёт оператором неизвестен.";
                }
                if (location) return "Не удалось определить страну выхода через Cloudflare.";
                return "Cloudflare не подтвердил выход через WARP. Проверьте соединение.";
            }
        }

        internal const string TestUrl = "https://detectportal.firefox.com/success.txt";

        // Test an HTTPS request via the same SOCKS port. curl -q ignores per-user
        // configuration. The command carries no user-selected URL or secrets.
        internal string Check(bool speed)
        {
            if (!speed && (Mode=="warp" || Mode=="sidewarp")) return WarpCheck();
            var args = "-q --silent --fail --connect-timeout 14 --max-time 28 --noproxy \"\" " +
                "--proxy socks5h://127.0.0.1:" + Port + (speed ? " -o NUL " : " --max-filesize 256 ") +
                "--write-out \"\\n%{http_code} %{time_total} %{size_download} %{speed_download}\" " +
                (speed ? "https://speed.cloudflare.com/__down?bytes=10000000" : TestUrl);
            var options = new ProcessStartInfo(Path.Combine(Environment.SystemDirectory, "curl.exe"), args)
            { UseShellExecute=false, CreateNoWindow=true, RedirectStandardOutput=true, RedirectStandardError=true };
            using (var p = Process.Start(options))
            {
                var output = p.StandardOutput.ReadToEndAsync();
                if (!p.WaitForExit(32000) || !output.Wait(1000)) { try { p.Kill(); } catch {} return "Время проверки истекло."; }
                string text=output.Result.Trim();
                int split=text.LastIndexOf('\n');
                var result = text.Substring(split+1).Split(' ');
                double seconds, rate;
                if (p.ExitCode != 0 || result.Length != 4 || result[0] != "200" ||
                    (!speed && (split<=0 || text.Substring(0,split).Trim()!="success")) ||
                    !double.TryParse(result[1], NumberStyles.Float, CultureInfo.InvariantCulture, out seconds) ||
                    !double.TryParse(result[3], NumberStyles.Float, CultureInfo.InvariantCulture, out rate))
                    return "Не удалось подтвердить доступ через Link. Проверьте подключение и повторите." +
                        (p.ExitCode==0 ? "" : " Код " + p.ExitCode + ".");
                if (speed) return "Cloudflare, " + result[2] + " байт за " + seconds.ToString("0.00") + " с, " + (rate * 8 / 1000000).ToString("0.00") + " Мбит/с.";
                return "Проверка пройдена. Ответ HTTPS от detectportal.firefox.com через Link за " + seconds.ToString("0.00") + " с.";
            }
        }

        public void Dispose()
        {
            closed = true;
            if (wifi != null) wifi.Dispose();
            if (Router != null) Router.Dispose();
            if (Ssh != null) Ssh.Dispose();
        }
    }
}
