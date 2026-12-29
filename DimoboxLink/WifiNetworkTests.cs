using System;
using System.Diagnostics;
using System.Net.NetworkInformation;
using System.Threading.Tasks;

namespace DimoboxLink
{
    internal static class WifiNetworkTests
    {
        static void Assert(bool condition, string what)
        {
            if (!condition) throw new InvalidOperationException(what);
        }

        [STAThread]
        static int Main(string[] args)
        {
            var nic = Guid.NewGuid();
            var selected = Guid.Empty;
            Assert(!WifiNetwork.Matches(null) && !WifiNetwork.Matches("") &&
                !WifiNetwork.Matches("bad-id") && !WifiNetwork.Matches(Guid.Empty.ToString("N")), "invalid profile");
            Assert(!WifiNetwork.Consider(ref selected, nic, NetworkInterfaceType.Wireless80211, false), "no gateway");
            Assert(!WifiNetwork.Consider(ref selected, Guid.Empty, NetworkInterfaceType.Wireless80211, true), "missing adapter id");
            Assert(WifiNetwork.Consider(ref selected, nic, NetworkInterfaceType.Wireless80211, true), "single Wi-Fi");
            Assert(WifiNetwork.Consider(ref selected, Guid.NewGuid(), (NetworkInterfaceType)53, true), "VPN overlay");
            Assert(WifiNetwork.Consider(ref selected, Guid.NewGuid(), NetworkInterfaceType.Tunnel, false), "tunnel");
            Assert(WifiNetwork.Consider(ref selected, Guid.NewGuid(), NetworkInterfaceType.Ethernet, false), "LAN without gateway");
            Assert(selected == nic, "adapter changed");
            Assert(!WifiNetwork.Consider(ref selected, Guid.NewGuid(), NetworkInterfaceType.Wireless80211, true), "two Wi-Fi adapters");
            Assert(!WifiNetwork.Consider(ref selected, Guid.NewGuid(), NetworkInterfaceType.Ethernet, true), "two gateways");
            Assert(!WifiNetwork.Consider(ref selected, Guid.NewGuid(), (NetworkInterfaceType)243, false), "GSM");
            Assert(!WifiNetwork.Consider(ref selected, Guid.NewGuid(), (NetworkInterfaceType)244, true), "CDMA");
            bool metered;
            Assert(WifiNetwork.AllowProfile(true, Guid.Empty, 1, out metered) && !metered, "unmetered profile");
            Assert(!WifiNetwork.AllowProfile(false, Guid.Empty, 1, out metered), "offline profile");
            Assert(!WifiNetwork.AllowProfile(true, nic, 1, out metered), "ambiguous profiles");
            Assert(WifiNetwork.Cost(new object()) == 0, "missing cost provider");
            foreach (uint cost in new uint[] { 0, 2, 4, 0x10001, 0x40001, 0x80001 })
                Assert(WifiNetwork.AllowProfile(true, Guid.Empty, cost, out metered) && metered, "metered or unknown network");
            Console.WriteLine("PASS: profiles, Wi-Fi, virtual adapters, competing uplinks and metering");

            if (args.Length == 1 && args[0] == "--live")
            {
                string actual = WifiNetwork.CurrentId(out metered);
                Assert(actual.Length == 32 && WifiNetwork.CurrentId() == actual, "No single Wi-Fi profile");
                Assert(!WifiNetwork.Matches(Guid.NewGuid().ToString("N")), "untrusted profile");
                var elapsed = Stopwatch.StartNew();
                Task.Run(() => {
                    Assert(WifiNetwork.Matches(actual), "changed profile");
                    Assert(WifiNetwork.Matches(actual, false) == !metered, "metered consent");
                    Assert(WifiNetwork.Matches(actual, true), "unchanged profile with consent");
                }).Wait();
                Console.WriteLine("PASS: local Wi-Fi recognized on STA and MTA, average {0:0.0} ms", elapsed.Elapsed.TotalMilliseconds / 3);
            }
            return 0;
        }
    }
}
