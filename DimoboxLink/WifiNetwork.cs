using System;
using System.Net.NetworkInformation;
using System.Runtime.InteropServices;

namespace DimoboxLink
{
    // Identify a Windows network profile, not a radio, SSID or IP address.
    // This is a local availability check. It cannot determine the ISP's tariff.
    internal static class WifiNetwork
    {
        // Partial dual interfaces in netlistmgr.h vtable order. Only enumerate
        // live connections, never read their name or change their configuration.
        [ComImport, Guid("DCB00000-570F-4A9B-8D69-199FDBA5723B"), InterfaceType(ComInterfaceType.InterfaceIsDual)]
        interface IManager
        {
            void Skip0(); void Skip1();
            void GetNetworkConnections(out IConnections list);
        }

        [ComImport, Guid("DCB00006-570F-4A9B-8D69-199FDBA5723B"), InterfaceType(ComInterfaceType.InterfaceIsDual)]
        interface IConnections
        {
            void Skip0();
            [PreserveSig] int Next(uint count, out IConnection item, out uint fetched);
        }

        [ComImport, Guid("DCB00005-570F-4A9B-8D69-199FDBA5723B"), InterfaceType(ComInterfaceType.InterfaceIsDual)]
        interface IConnection
        {
            void GetNetwork(out INetwork network);
            void Skip1();
            void IsConnected([MarshalAs(UnmanagedType.VariantBool)] out bool connected);
            void Skip3(); void Skip4();
            void GetAdapterId(out Guid id);
        }

        [ComImport, Guid("DCB00002-570F-4A9B-8D69-199FDBA5723B"), InterfaceType(ComInterfaceType.InterfaceIsDual)]
        interface INetwork
        {
            void Skip0(); void Skip1(); void Skip2(); void Skip3();
            void GetNetworkId(out Guid id);
        }

        [ComImport, Guid("DCB0000A-570F-4A9B-8D69-199FDBA5723B"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
        interface ICost { [PreserveSig] int GetCost(out uint cost); }

        internal static bool Consider(ref Guid wifi, Guid id, NetworkInterfaceType type, bool gateway)
        {
            // IF_TYPE_PROP_VIRTUAL (e.g. Quattro), tunnels and loopback are
            // overlays. Active WWAN may use a point-to-point link without a gateway.
            if ((int)type == 53 || type == NetworkInterfaceType.Tunnel || type == NetworkInterfaceType.Loopback) return true;
            if ((int)type == 243 || (int)type == 244) return false;
            if (type != NetworkInterfaceType.Wireless80211) return !gateway;
            if (wifi != Guid.Empty || !gateway || id == Guid.Empty) return false;
            wifi = id;
            return true;
        }

        static Guid WifiAdapter()
        {
            Guid wifi = Guid.Empty;
            foreach (var nic in NetworkInterface.GetAllNetworkInterfaces())
                if (nic.OperationalStatus == OperationalStatus.Up &&
                    !Consider(ref wifi, new Guid(nic.Id), nic.NetworkInterfaceType,
                        nic.GetIPProperties().GatewayAddresses.Count > 0)) return Guid.Empty;
            return wifi;
        }

        // Missing cost metadata is not evidence that the Wi-Fi is unmetered.
        // Require explicit consent unless Windows reports exactly UNRESTRICTED.
        internal static uint Cost(object connection)
        {
            try
            {
                var billing = connection as ICost;
                uint value;
                return billing != null && billing.GetCost(out value) == 0 ? value : 0;
            }
            catch (Exception) { return 0; }
        }

        internal static bool AllowProfile(bool connected, Guid previous, uint cost, out bool metered)
        {
            metered = cost != 1;
            return connected && previous == Guid.Empty;
        }

        static Guid Profile(Guid wifi, bool checkCost, out bool metered)
        {
            metered = true;
            var clsid = new Guid("DCB00C01-570F-4A9B-8D69-199FDBA5723B");
            var manager = (IManager)Activator.CreateInstance(Type.GetTypeFromCLSID(clsid));
            IConnections list = null;
            Guid id = Guid.Empty;
            try
            {
                manager.GetNetworkConnections(out list);
                while (true)
                {
                    IConnection item;
                    uint fetched;
                    int hr = list.Next(1, out item, out fetched);
                    INetwork network = null;
                    try
                    {
                        if (hr == 1 && fetched == 0) return id; // S_FALSE, end of enumeration
                        if (hr != 0 || fetched != 1 || item == null) return Guid.Empty;
                        Guid adapter;
                        item.GetAdapterId(out adapter);
                        if (adapter != wifi) continue;
                        bool connected;
                        item.IsConnected(out connected);
                        if (!AllowProfile(connected, id, checkCost ? Cost(item) : 0, out metered)) return Guid.Empty;
                        item.GetNetwork(out network);
                        network.GetNetworkId(out id);
                        if (id == Guid.Empty) return Guid.Empty;
                    }
                    finally
                    {
                        if (network != null) Marshal.ReleaseComObject(network);
                        if (item != null) Marshal.ReleaseComObject(item);
                    }
                }
            }
            finally
            {
                if (list != null) Marshal.ReleaseComObject(list);
                Marshal.ReleaseComObject(manager);
            }
        }

        static string Read(bool checkCost, out bool metered)
        {
            metered = true;
            try
            {
                var wifi = WifiAdapter();
                if (wifi == Guid.Empty) return "";
                bool needsConsent;
                var profile = Profile(wifi, checkCost, out needsConsent);
                if (profile == Guid.Empty || wifi != WifiAdapter()) return "";
                metered = needsConsent;
                return profile.ToString("N");
            }
            catch (Exception) { return ""; } // COM not supported, adapter changed, access denied
        }

        internal static string CurrentId(out bool metered)
        {
            return Read(true, out metered);
        }

        internal static string CurrentId()
        {
            bool unused;
            return Read(false, out unused);
        }

        // Identity-only check, for sessions with consent for this network.
        internal static bool Matches(string saved)
        {
            return Matches(saved, true);
        }

        internal static bool Matches(string saved, bool allowMetered)
        {
            Guid expected;
            if (!Guid.TryParseExact(saved, "N", out expected) || expected == Guid.Empty) return false;
            bool metered;
            // Once approved for this session, skip the optional cost RPC.
            string actual = Read(!allowMetered, out metered);
            return (allowMetered || !metered) && expected.ToString("N") == actual;
        }
    }
}
