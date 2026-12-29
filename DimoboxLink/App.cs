using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Reflection;
using System.Threading;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Markup;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Shapes;
using System.Windows.Threading;
using Path = System.IO.Path;

[assembly: AssemblyTitle("Dimobox Link")]
[assembly: AssemblyProduct("Dimobox Link")]
[assembly: AssemblyVersion("1.4.0.0")]
[assembly: AssemblyFileVersion("1.4.0.0")]

namespace DimoboxLink
{
    internal sealed class App
    {
        readonly Window w;
        readonly string dir;
        readonly Budget normal;
        Budget budget;
        WifiProfile wifi;
        readonly DispatcherTimer timer = new DispatcherTimer();
        readonly List<string> ids = new List<string>();
        readonly CultureInfo ru = CultureInfo.GetCultureInfo("ru-RU");
        readonly Stopwatch time = Stopwatch.StartNew();
        long lastBytes, lastMs;
        string mode="auto", value="";
        Session session, starting;
        bool busy, checking, closing;
        int ticks;
        static readonly string data = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"DimoboxLink");

        [STAThread]
        static int Main(string[] args)
        {
            bool preview = args.Length == 2 && args[0]=="--preview";
            bool first;
            using (var mutex = new Mutex(true,preview ? null : @"Local\DimoboxLinkUser1",out first))
            {
                if (!first)
                {
                    MessageBox.Show("Dimobox Link уже запущен. Выберите его окно на панели задач.", "Dimobox Link");
                    return 0;
                }
                try
                {
                    CultureInfo.CurrentCulture = CultureInfo.GetCultureInfo("ru-RU");
                    var app = new Application();
                    var main = new App(preview ? Path.GetDirectoryName(Path.GetFullPath(args[1])) : data);
                    if (preview) { main.Preview(args[1]); return 0; }
                    return app.Run(main.w);
                }
                catch(Exception ex)
                {
                    if(preview) File.WriteAllText(args[1]+".err",ex.ToString());
                    else MessageBox.Show("Не удалось открыть Link. Проверьте доступ к папке %LOCALAPPDATA%\\DimoboxLink и файлу счётчика.\n" + ex.Message,"Dimobox Link");
                    return 1;
                }
            }
        }

        T C<T>(string name) where T:class { return (T)w.FindName(name); }
        Button B(string name){return C<Button>(name);}
        TextBlock T(string name){return C<TextBlock>(name);}
        TextBox Input(string name){return C<TextBox>(name);}
        ComboBox Pick { get {return C<ComboBox>("Mode");} }
        static Brush Paint(string hex) {return (Brush)new BrushConverter().ConvertFromString(hex);}
        void Say(string msg, bool problem=false)
        {
            var label=T("Message"); label.Text=msg;
            label.Visibility=msg.Length==0 ? Visibility.Collapsed : Visibility.Visible;
            label.Foreground=Paint(problem ? "#A34122" : "#135F55");
        }

        App(string directory)
        {
            dir=directory;
            string config = Path.Combine(dir,"route.txt");
            string usage = Path.Combine(dir,"usage.txt");
            bool fresh = !File.Exists(usage) && !File.Exists(config);
            wifi=WifiProfile.Load(dir,fresh);
            normal=new Budget(usage,()=>DateTime.Now);
            if(fresh) WifiProfile.Save(dir,wifi);
            budget=wifi==null ? normal : WifiBudget();
            if(File.Exists(config))
            {
                var lines=File.ReadAllLines(config);
                if(lines.Length==2) { mode=lines[0]; value=lines[1]; }
            }
            using(var xaml=Assembly.GetExecutingAssembly().GetManifestResourceStream("Main.xaml"))
                w=(Window)XamlReader.Load(xaml);
            w.MaxHeight=Math.Max(360,SystemParameters.WorkArea.Height-20);
            B("WifiButton").Click += delegate { ToggleWifi(); };
            C<CheckBox>("OnlyQuattro").IsChecked=wifi!=null && wifi.Quattro;
            C<CheckBox>("OnlyQuattro").Click += delegate { WifiSource(); };
            B("Launch").Click += async delegate { await Action("launch"); };
            B("Start").Click += async delegate {
                if(session!=null) Stop("Link остановлен. Основное подключение VPN не изменилось.");
                else await Action("start");
            };
            B("Test").Click += async delegate { await Action("test"); };
            B("Geo").Click += async delegate { await Action("geo"); };
            B("Edit").Click += delegate { if (Editing) CloseSettings(); else Edit(); };
            B("Apply").Click += delegate { Apply(); };
            B("Cancel").Click += delegate { CloseSettings(); };
            B("Help").Click += delegate {
                try { Process.Start(new ProcessStartInfo(Path.Combine(Environment.SystemDirectory,"notepad.exe"),
                    "\""+Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"README.txt")+"\""){UseShellExecute=false}); }
                catch {Say("Справка находится рядом с программой в README.txt.",true);}
            };
            Pick.SelectionChanged += delegate { Describe(); };
            Input("Price").TextChanged += delegate { Estimate(); };
            Input("People").TextChanged += delegate { Estimate(); };
            C<Grid>("Track").SizeChanged += delegate { UpdateBar(); };
            w.Closing += delegate {
                closing=true; timer.Stop();
                if (starting!=null) starting.Dispose();
                if (session!=null) session.Dispose();
                try {budget.Save();} catch {}
            };
            w.Loaded += async delegate { timer.Start(); await Detect(); };
            timer.Interval=TimeSpan.FromSeconds(1);
            timer.Tick += delegate { Tick(); };
            lastBytes=budget.Used; lastMs=time.ElapsedMilliseconds;
            Estimate(); Render(); Meter();
        }

        Budget WifiBudget()
        {
            return new Budget(Path.Combine(dir,"usage-wifi.txt"),()=>DateTime.Now,true);
        }

        bool OnlyQuattro { get {return C<CheckBox>("OnlyQuattro").IsChecked==true;} }
        bool CanChangeWifi { get {return !closing && !busy && !checking && session==null && !Editing;} }
        void ToggleWifi()
        {
            if(!CanChangeWifi) return;
            bool enable=wifi==null;
            try
            {
                var next=enable ? new WifiProfile(OnlyQuattro) : null;
                budget.Save();
                var nextBudget=enable ? WifiBudget() : normal;
                nextBudget.Tick();
                WifiProfile.Save(dir,next);
                wifi=next;
                budget=nextBudget;
                lastBytes=budget.Used; lastMs=time.ElapsedMilliseconds;
                Say(enable ? "Выбран Wi-Fi. Нажмите «Проверить» или откройте Edge InPrivate." :
                    "Восстановлены обычное подключение и его счётчик.");
            }
            catch {Say("Не удалось сменить режим. Проверьте файлы настроек Link.",true);}
            finally {Render(); Meter(); DetectLater();}
        }

        void WifiSource()
        {
            if(wifi!=null && CanChangeWifi)
            {
                try
                {
                    var changed=new WifiProfile(OnlyQuattro);
                    WifiProfile.Save(dir,changed);
                    wifi=changed;
                    Say("Источник сохранён. Нажмите «Проверить» для проверки HTTPS.");
                }
                catch
                {
                    C<CheckBox>("OnlyQuattro").IsChecked=wifi.Quattro;
                    Say("Не удалось сохранить выбор подключения.",true);
                }
            }
            Render();
        }

        void Estimate()
        {
            int price,n;
            if(int.TryParse(Input("Price").Text,out price) && price>=0 &&
               int.TryParse(Input("People").Text,out n) && n>0)
                T("Estimate").Text=(price/(decimal)n).ToString("0.##",ru)+" ₽ в месяц на человека. Для одновременных 100 Мбит/с каждому нужно от " + (100*n) + " Мбит/с суммарно.";
            else T("Estimate").Text="Введите цену и число участников больше нуля.";
        }

        bool Editing {get{return C<Border>("Settings").Visibility==Visibility.Visible;}}
        void Add(string id, string label) {ids.Add(id); Pick.Items.Add(label);}
        void Edit()
        {
            C<Border>("Settings").Visibility=Visibility.Visible;
            Pick.Items.Clear(); ids.Clear();
            Add("auto","Авто  ·  запущенный VPN с SOCKS5");
            Add("warp","Cloudflare WARP  ·  локальный прокси");
            Add("sidewarp","WARP в Dimobox VPN  ·  порт 10810");
            Add("dimobox","Dimobox VPN Client  ·  активный локальный прокси");
            Add("local","Свой порт SOCKS5 на этом ПК");
            foreach(var nic in TunRoute.List()) Add("tun:"+nic.Id,"Адаптер  ·  "+nic.Name);
            if(SshRoute.Supported) Add("ssh","Свой сервер  ·  OpenSSH");
            string current=mode=="tun" ? "tun:"+value : mode;
            Pick.SelectedIndex=ids.IndexOf(current);
            if(Pick.SelectedIndex<0) C<TextBlock>("ModeHint").Text="Текущий источник недоступен. Выберите другой или включите VPN.";
            Input("Cap").Text=(budget.Limit/Budget.GB).ToString();
            C<CheckBox>("Hard").IsChecked=budget.Hard;
            B("Edit").Content="Свернуть";
            Render(); Pick.Focus();
            C<Border>("Settings").BringIntoView();
        }
        void Describe()
        {
            int index=Pick.SelectedIndex;
            if(index<0||index>=ids.Count) return;
            string key=ids[index];
            Input("Address").Visibility=key=="local"||key=="ssh" ? Visibility.Visible : Visibility.Collapsed;
            Input("Address").Text=key==mode ? value : key=="local" ? "1080" : "";
            T("ModeHint").Text=key=="warp" ? "Включите локальный прокси в приложении Cloudflare WARP. Link проверит его порт. Проверка выхода через Cloudflare не подтверждает льготную тарификацию." :
                key=="sidewarp" ? "В Dimobox VPN откройте «Сервисы» → «Локальные порты» → «Запустить WARP». При ошибке Link не переключится на другой VPN." :
                key=="dimobox" ? "Включите профиль в Dimobox VPN Client в режиме локального прокси. Для выбора конкретного порта задайте его вручную." :
                key=="auto" ? "Сначала Quattro, затем Happ, Incy и другие известные клиенты с локальным SOCKS5. При нескольких VPN укажите порт вручную." :
                key=="local" ? "Укажите только номер порта SOCKS5 без пароля. Адрес всегда 127.0.0.1." :
                key=="ssh" ? "Введите user@host для доверенного сервера на порту 22. Нужны ключ входа и уже проверенный ключ сервера. Адрес хранится только до закрытия Link." :
                "Только TCP по IPv4. Используется DNS выбранного адаптера. Если адаптер исчезнет, Link остановится.";
        }
        void CloseSettings()
        {
            C<Border>("Settings").Visibility=Visibility.Collapsed;
            B("Edit").Content="Настроить"; Render();
        }
        void Apply()
        {
            int idx=Pick.SelectedIndex,cap,port;
            if(idx<0) {Say("Выберите способ подключения.",true);return;}
            string key=ids[idx], v=Input("Address").Text.Trim();
            if(!int.TryParse(Input("Cap").Text,out cap)||cap<1||cap>99999)
                {Say("Введите порог от 1 до 99 999 ГБ.",true);return;}
            if(key=="local" && (!int.TryParse(v,out port) || port<1 || port>65535))
                {Say("Порт должен быть от 1 до 65535.",true);return;}
            if(key=="ssh" && (v.Length==0||!v.Contains("@")))
                {Say("Укажите SSH в формате user@host.",true);return;}
            if(key.StartsWith("tun:")) {v=key.Substring(4);key="tun";}
            if(key=="auto" || key=="dimobox" || key=="warp" || key=="sidewarp") v="";
            try
            {
                budget.Configure(cap,C<CheckBox>("Hard").IsChecked==true);
                File.WriteAllLines(Path.Combine(dir,"route.txt"),new[]{key,key=="ssh"?"":v});
                mode=key;value=v;
            }
            catch{Say("Не удалось сохранить настройки. Проверьте место на диске.",true);return;}
            CloseSettings(); Meter(); Say("Настройки сохранены."); DetectLater();
        }
        async void DetectLater(){await Detect();}
        async Task Detect()
        {
            if(wifi!=null||mode!="auto"||busy||closing||session!=null) return;
            try
            {
                string name="";
                int port=await Task.Run(()=>Endpoints.FindVpn(out name));
                if(wifi!=null||mode!="auto"||busy||closing||session!=null||Editing) return;
                if(port>0) ShowSource(name,port);
                else T("Details").Text="Включите VPN или выберите его адаптер в настройках.";
            }
            catch{if(!closing && wifi==null && !busy && session==null) Say("Выберите порт или адаптер в настройках.",true);}
        }
        void ShowSource(string name, int port)
        {
            T("RouteName").Text = name=="quattro-tunnel" ? "Quattro VPN" : name;
            T("Details").Text="Найден SOCKS5 на 127.0.0.1:"+port+". Link готов к запуску.";
        }

        void Render()
        {
            bool on=session!=null;
            bool usingWifi=wifi!=null;
            C<Border>("WifiCard").Visibility=Editing ? Visibility.Collapsed : Visibility.Visible;
            C<CheckBox>("OnlyQuattro").IsEnabled=B("WifiButton").IsEnabled=CanChangeWifi;
            B("WifiButton").Content=usingWifi?"Обычный режим":"Выбрать Wi-Fi";
            B("WifiButton").ToolTip=on?"Сначала остановите Link. Quattro останется включённым.":
                usingWifi?"Вернуться к обычным настройкам. Статистика Wi-Fi сохранится.":"Отдельный счётчик Wi-Fi без автоостановки по объёму.";
            T("WifiTitle").Text=usingWifi?"Wi-Fi без лимита Link":"Режим Wi-Fi";
            T("WifiHint").Text=!usingWifi?"Работает в разных сетях Wi-Fi без привязки к роутеру. Отдельный сервер и подписка Link не нужны.":
                OnlyQuattro?"Только локальный прокси Quattro. При его отключении или смене Wi-Fi Link остановится.":
                "Без отдельного сервера. Используются маршруты и DNS Windows, включая активный VPN. При смене Wi-Fi Link остановится.";
            C<CheckBox>("OnlyQuattro").Visibility=usingWifi?Visibility.Visible:Visibility.Collapsed;
            B("Edit").Visibility=C<Expander>("Costs").Visibility=usingWifi?Visibility.Collapsed:Visibility.Visible;
            T("TrafficTitle").Text=usingWifi?"Трафик Link по Wi-Fi":"Трафик Link";
            B("Launch").IsEnabled=!busy&&!Editing&&!budget.Full;
            B("Start").Content=on?"Остановить Link":"Включить прокси";
            B("Start").IsEnabled=!busy&&!Editing&&(on||!budget.Full);
            B("Test").IsEnabled=!busy&&!Editing&&!checking&&!budget.Full;
            B("Geo").IsEnabled=B("Test").IsEnabled;
            B("Test").Content=checking ? "Проверка…" : "Проверить";
            B("Edit").IsEnabled=!busy&&!checking&&!on&&!usingWifi;
            B("Edit").ToolTip=on?"Сначала остановите Link. Ваш VPN останется включённым.":null;
            C<Ellipse>("Dot").Fill=Paint(on?"#66E2C3":"#A7BBCD");
            T("State").Text=on?"Прокси Link включён":busy?"Подключение…":budget.Full?"Передача остановлена":"Link выключен";
            T("RouteName").Text=on?session.Name:mode=="dimobox"?"Dimobox VPN Client":mode=="local"?"SOCKS5 на этом ПК":mode=="ssh"?"Свой сервер SSH":mode=="tun"?"Адаптер VPN":"Автопоиск VPN";
            T("Details").Text=on?session.Detail:mode=="local"?"Порт VPN   127.0.0.1:"+value:
                mode=="ssh" && value==""?"Заново укажите узел в настройках.":"Включите VPN в его обычном приложении.";
            if(usingWifi && !on)
            {
                T("RouteName").Text=wifi.Quattro?"Wi-Fi через Quattro VPN":"Wi-Fi через Windows";
                T("Details").Text="При каждом запуске Link проверит текущую сеть Wi-Fi.";
            }
            bool warp=!usingWifi && (mode=="warp" || mode=="sidewarp");
            if(warp && !on){
                T("RouteName").Text=mode=="warp" ? "Cloudflare WARP" : "WARP в Dimobox VPN";
                T("Details").Text=mode=="warp" ? "Только локальный SOCKS5 службы WARP." : "Только локальный порт Dimobox 10810.";
            }
            B("Test").ToolTip=warp ? "Проверка WARP на www.cloudflare.com через Link" : "HTTPS-запрос к detectportal.firefox.com через Link";
        }

        async Task Action(string intent)
        {
            if(busy||Editing||closing) return;
            Say("");
            if(session==null)
            {
                busy=true; Render();
                var s=starting=wifi==null ? new Session(mode,value,budget) : new Session(wifi.Mode,"",budget);
                if(wifi!=null) s.AcceptMetered = () => w.Dispatcher.Invoke(() =>
                    !closing && MessageBox.Show(w,
                    "Windows отмечает сеть как лимитную или не знает её тариф. В режиме Wi-Fi Link продолжит передачу при любом объёме. Возможны расходы по тарифу оператора. Продолжить этот сеанс?",
                    "Проверка сети Wi-Fi",MessageBoxButton.YesNo,MessageBoxImage.Warning,MessageBoxResult.No)==MessageBoxResult.Yes);
                try
                {
                    await Task.Run(()=>s.Start());
                    if(closing){s.Dispose();return;}
                    session=s;
                }
                catch(Exception e)
                {
                    s.Dispose();
                    Say(e is InvalidOperationException ? e.Message : "Не удалось открыть локальный порт Link. Повторите попытку.",true);
                    return;
                }
                finally{starting=null;busy=false;Render();}
            }
            if(intent=="launch")
            {
                try {session.Browser(); Say("Работает только отдельное окно Edge. После остановки Link откройте новое окно через эту кнопку.");}
                catch(Exception){Say("Не удалось открыть Edge. Можно задать адрес SOCKS5 Link в другом приложении.",true);}
            }
            else if(intent=="test" || intent=="geo")
            {
                Session active=session;
                checking=true; Render();
                try
                {
                    if(intent=="geo") T("Location").Text="Запрос к Cloudflare через Link…";
                    string result=await Task.Run(()=>intent=="geo" ? active.WarpCheck(true) : active.Check(false));
                    if(session==active) {
                        if(intent=="geo") T("Location").Text=result.Replace("Проверка пройдена. ","");
                        else Say(result,!result.StartsWith("Проверка пройдена"));
                    }
                }
                catch{if(session==active) {
                    if(intent=="geo") T("Location").Text="Страна выхода не определена.";
                    else Say("Не удалось запустить проверку HTTPS.",true);
                }}
                finally{checking=false;Render();}
            }
            else Say("Задайте адрес SOCKS5 Link в нужном приложении или откройте Edge InPrivate.");
        }

        void Stop(string reason)
        {
            if(session!=null) session.Dispose();
            session=null; Render(); Say(reason);
            try {budget.Save();} catch {Say("Не удалось записать счётчик. Передача остановлена.",true);}
            DetectLater();
        }

        void Tick()
        {
            try
            {
                budget.Tick();
                if(session!=null && (budget.Full || !session.Available()))
                    Stop(budget.Full ? "Достигнут порог. Link остановлен." : wifi!=null ?
                        (wifi.Quattro?"Wi-Fi или Quattro недоступны. Link остановлен.":"Сеть Wi-Fi сменилась или недоступна. Запустите Link заново.") :
                        "VPN недоступен. Link остановлен без переключения на прямое соединение.");
                if(budget.Failed) Say("Счётчик недоступен. Link остановлен.",true);
                if(++ticks%15==0 && !Editing && session==null && !busy) DetectLater();
                Meter();
            }
            catch {if(session!=null)Stop("Ошибка счётчика или адаптера. Link остановлен.");}
        }
        void Meter()
        {
            long used=budget.Used,ms=time.ElapsedMilliseconds;
            double mbps=Math.Max(0,used-lastBytes)*.008/Math.Max(1,ms-lastMs);
            lastBytes=used;lastMs=ms;
            T("Spent").Text=used<1000000 ? (used/1000d).ToString("0.#")+" КБ":
                 used<Budget.GB?(used/1000000d).ToString("0.##")+" МБ":(used/(double)Budget.GB).ToString("0.##")+" ГБ";
            T("Month").Text=DateTime.Now.ToString("MMMM yyyy",ru);
            T("Rate").Text=mbps.ToString("0.0");
            T("Active").Text=session==null?"0":session.Router.Active.ToString();
            T("Breakdown").Text=session==null?"Включите Link для учёта трафика сеанса.":session.Router.Summary;
            if(session==null) T("Location").Text="Проверка отправит один запрос через Link в Cloudflare.";
            C<Grid>("Track").Visibility=wifi==null ? Visibility.Visible : Visibility.Collapsed;
            if(wifi!=null)
            {
                T("Max").Text="за месяц";
                T("Info").Text="Отдельный счётчик без автоостановки. Раздача с телефона может расходовать мобильный пакет.";
                T("Info").Foreground=Paint("#135F55");
                return;
            }
            T("Max").Text="из "+(budget.Limit/Budget.GB)+" ГБ за месяц";
            bool near=used>=budget.Limit*.8;
            T("Info").Text=(near?"Использовано "+(100d*used/budget.Limit).ToString("0.#")+"%. ":"")+
               (budget.Hard?"При достижении порога остановится только Link.":"Порог служит предупреждением. Автостоп выключен.");
            T("Info").Foreground=Paint(near?"#A34122":"#52667F");
            UpdateBar();
        }
        void UpdateBar()
        {
            double ratio=budget.Used/(double)budget.Limit;
            var bar=C<Border>("Bar");
            bar.Width=C<Grid>("Track").ActualWidth*Math.Min(1,ratio);
            bar.Background=Paint(ratio>=.8?"#DD7446":"#078976");
        }
        void Preview(string file)
        {
            if(file.Contains("wifi") || file.Contains("normal"))
            {
                wifi=file.Contains("wifi") ? new WifiProfile(file.Contains("wifiq")) : null;
                C<CheckBox>("OnlyQuattro").IsChecked=wifi!=null && wifi.Quattro;
                budget=wifi==null ? normal : WifiBudget();
                Render(); Meter();
            }
            if(file.Contains("options")) Edit();
            if(file.Contains("diag")) C<Expander>("Diagnostics").IsExpanded=true;
            if(file.Contains("cost")) C<Expander>("Costs").IsExpanded=true;
            var view=(FrameworkElement)w.Content;
            view.Measure(new Size(630,1300));
            view.Arrange(new Rect(0,0,630,view.DesiredSize.Height));
            view.UpdateLayout();
            var bmp=new RenderTargetBitmap(630,(int)Math.Ceiling(view.ActualHeight),96,96,PixelFormats.Pbgra32);
            var bg=new DrawingVisual();
            using(var dc=bg.RenderOpen()) dc.DrawRectangle(w.Background,null,new Rect(0,0,630,bmp.PixelHeight));
            bmp.Render(bg); bmp.Render(view);
            var png=new PngBitmapEncoder(); png.Frames.Add(BitmapFrame.Create(bmp));
            using(var stream=File.Create(file)) png.Save(stream);
        }
    }
}
