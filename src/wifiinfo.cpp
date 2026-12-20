#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <winsock2.h>
#include <windows.h>
#include <wlanapi.h>
#include <iphlpapi.h>
#include <ws2tcpip.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

// Read-only diagnostics for the Wi-Fi network this machine is currently
// connected to. This program never reads saved profiles or passwords.

class WinsockSession {
public:
    WinsockSession() : result_(WSAStartup(MAKEWORD(2, 2), &data_)) {}
    ~WinsockSession() {
        if (result_ == 0) WSACleanup();
    }

    WinsockSession(const WinsockSession&) = delete;
    WinsockSession& operator=(const WinsockSession&) = delete;

    bool started() const { return result_ == 0; }
    int error() const { return result_; }

private:
    WSADATA data_{};
    int result_;
};

static std::string toUtf8(const std::wstring& text) {
    if (text.empty()) return {};
    int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                                   nullptr, 0, nullptr, nullptr);
    if (size <= 0) return {};
    std::string result(static_cast<size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                        result.data(), size, nullptr, nullptr);
    return result;
}

static std::string guidToString(const GUID& guid) {
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer),
                  "{%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}",
                  static_cast<unsigned long>(guid.Data1), guid.Data2, guid.Data3,
                  guid.Data4[0], guid.Data4[1], guid.Data4[2], guid.Data4[3],
                  guid.Data4[4], guid.Data4[5], guid.Data4[6], guid.Data4[7]);
    return buffer;
}

static std::string ssidToString(const DOT11_SSID& ssid) {
    if (ssid.uSSIDLength == 0) return "(hidden)";
    return std::string(reinterpret_cast<const char*>(ssid.ucSSID), ssid.uSSIDLength);
}

static std::string macToString(const DOT11_MAC_ADDRESS& mac) {
    char buffer[18];
    std::snprintf(buffer, sizeof(buffer), "%02X:%02X:%02X:%02X:%02X:%02X",
                  mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    return buffer;
}

static const char* authAlgorithmName(DOT11_AUTH_ALGORITHM value) {
    switch (value) {
        case DOT11_AUTH_ALGO_80211_OPEN: return "Open";
        case DOT11_AUTH_ALGO_80211_SHARED_KEY: return "Shared key";
        case DOT11_AUTH_ALGO_WPA: return "WPA";
        case DOT11_AUTH_ALGO_WPA_PSK: return "WPA-PSK";
        case DOT11_AUTH_ALGO_WPA_NONE: return "WPA-None";
        case DOT11_AUTH_ALGO_RSNA: return "WPA2-Enterprise (802.1X)";
        case DOT11_AUTH_ALGO_RSNA_PSK: return "WPA2-Personal (PSK)";
        case DOT11_AUTH_ALGO_WPA3: return "WPA3-Enterprise";
        case DOT11_AUTH_ALGO_WPA3_SAE: return "WPA3-Personal (SAE)";
        case DOT11_AUTH_ALGO_OWE: return "OWE";
        default: return "Unknown";
    }
}

static const char* cipherAlgorithmName(DOT11_CIPHER_ALGORITHM value) {
    switch (value) {
        case DOT11_CIPHER_ALGO_NONE: return "None";
        case DOT11_CIPHER_ALGO_WEP40: return "WEP-40";
        case DOT11_CIPHER_ALGO_TKIP: return "TKIP";
        case DOT11_CIPHER_ALGO_CCMP: return "CCMP (AES)";
        case DOT11_CIPHER_ALGO_WEP104: return "WEP-104";
        case DOT11_CIPHER_ALGO_BIP: return "BIP";
        case DOT11_CIPHER_ALGO_GCMP: return "GCMP";
        case DOT11_CIPHER_ALGO_GCMP_256: return "GCMP-256";
        case DOT11_CIPHER_ALGO_CCMP_256: return "CCMP-256";
        case DOT11_CIPHER_ALGO_BIP_GMAC_128: return "BIP-GMAC-128";
        case DOT11_CIPHER_ALGO_BIP_GMAC_256: return "BIP-GMAC-256";
        case DOT11_CIPHER_ALGO_BIP_CMAC_256: return "BIP-CMAC-256";
        default: return "Unknown";
    }
}

static const char* phyTypeName(DOT11_PHY_TYPE value) {
    switch (value) {
        case dot11_phy_type_fhss: return "FHSS";
        case dot11_phy_type_dsss: return "DSSS";
        case dot11_phy_type_irbaseband: return "IR";
        case dot11_phy_type_ofdm: return "802.11a/g (OFDM)";
        case dot11_phy_type_hrdsss: return "802.11b (HR-DSSS)";
        case dot11_phy_type_erp: return "802.11g (ERP)";
        case dot11_phy_type_ht: return "802.11n (HT)";
        case dot11_phy_type_vht: return "802.11ac (VHT)";
        case dot11_phy_type_he: return "802.11ax (HE)";
        case dot11_phy_type_eht: return "802.11be (EHT)";
        default: return "Unknown";
    }
}

static const char* bssTypeName(DOT11_BSS_TYPE value) {
    switch (value) {
        case dot11_BSS_type_infrastructure: return "Infrastructure";
        case dot11_BSS_type_independent: return "Ad-hoc";
        default: return "Unknown";
    }
}

static int frequencyToChannel(ULONG frequency) {
    if (frequency == 2484) return 14;
    if (frequency >= 2412 && frequency <= 2472) return static_cast<int>((frequency - 2407) / 5);
    if (frequency >= 5000 && frequency < 5925) return static_cast<int>((frequency - 5000) / 5);
    if (frequency >= 5950 && frequency <= 7115) return static_cast<int>((frequency - 5950) / 5);
    return 0;
}

static void printIpConfiguration(const GUID& interfaceGuid) {
    ULONG size = 16 * 1024;
    std::vector<BYTE> buffer(size);
    ULONG flags = GAA_FLAG_INCLUDE_GATEWAYS | GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST;

    IP_ADAPTER_ADDRESSES* adapters = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
    ULONG result = GetAdaptersAddresses(AF_UNSPEC, flags, nullptr, adapters, &size);
    if (result == ERROR_BUFFER_OVERFLOW) {
        buffer.resize(size);
        adapters = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
        result = GetAdaptersAddresses(AF_UNSPEC, flags, nullptr, adapters, &size);
    }
    if (result != NO_ERROR) {
        std::printf("  IP configuration: unavailable (GetAdaptersAddresses error %lu)\n", result);
        return;
    }

    const std::string target = guidToString(interfaceGuid);
    for (IP_ADAPTER_ADDRESSES* adapter = adapters; adapter; adapter = adapter->Next) {
        if (!adapter->AdapterName || _stricmp(adapter->AdapterName, target.c_str()) != 0) continue;

        for (IP_ADAPTER_UNICAST_ADDRESS* address = adapter->FirstUnicastAddress; address;
             address = address->Next) {
            char host[NI_MAXHOST] = {0};
            if (getnameinfo(address->Address.lpSockaddr, address->Address.iSockaddrLength,
                            host, sizeof(host), nullptr, 0, NI_NUMERICHOST) == 0) {
                const char* family =
                    address->Address.lpSockaddr->sa_family == AF_INET ? "IPv4" : "IPv6";
                std::printf("  %-16s %s\n", family, host);
            }
        }

        for (IP_ADAPTER_GATEWAY_ADDRESS* gateway = adapter->FirstGatewayAddress; gateway;
             gateway = gateway->Next) {
            char host[NI_MAXHOST] = {0};
            if (getnameinfo(gateway->Address.lpSockaddr, gateway->Address.iSockaddrLength,
                            host, sizeof(host), nullptr, 0, NI_NUMERICHOST) == 0) {
                std::printf("  %-16s %s\n", "Gateway", host);
            }
        }

        for (IP_ADAPTER_DNS_SERVER_ADDRESS* dns = adapter->FirstDnsServerAddress; dns;
             dns = dns->Next) {
            char host[NI_MAXHOST] = {0};
            if (getnameinfo(dns->Address.lpSockaddr, dns->Address.iSockaddrLength,
                            host, sizeof(host), nullptr, 0, NI_NUMERICHOST) == 0) {
                std::printf("  %-16s %s\n", "DNS", host);
            }
        }
        return;
    }

    std::printf("  IP configuration: no matching adapter found\n");
}

static void printInterfaceInfo(HANDLE client, const WLAN_INTERFACE_INFO& interfaceInfo) {
    std::printf("Interface: %s\n", toUtf8(interfaceInfo.strInterfaceDescription).c_str());
    std::printf("  GUID: %s\n", guidToString(interfaceInfo.InterfaceGuid).c_str());

    WLAN_INTERFACE_STATE state = wlan_interface_state_not_ready;
    DWORD stateSize = 0;
    PVOID stateData = nullptr;
    const DWORD stateResult = WlanQueryInterface(
        client, &interfaceInfo.InterfaceGuid, wlan_intf_opcode_interface_state,
        nullptr, &stateSize, &stateData, nullptr);

    if (stateResult != ERROR_SUCCESS || !stateData ||
        stateSize < sizeof(WLAN_INTERFACE_STATE)) {
        std::printf("  State: Unknown (WlanQueryInterface error %lu)\n\n",
                    stateResult == ERROR_SUCCESS ? ERROR_INVALID_DATA : stateResult);
        if (stateData) WlanFreeMemory(stateData);
        return;
    }

    state = *static_cast<WLAN_INTERFACE_STATE*>(stateData);
    WlanFreeMemory(stateData);

    const char* stateName = "Unknown";
    switch (state) {
        case wlan_interface_state_connected: stateName = "Connected"; break;
        case wlan_interface_state_ad_hoc_network_formed: stateName = "Ad-hoc network"; break;
        case wlan_interface_state_disconnecting: stateName = "Disconnecting"; break;
        case wlan_interface_state_disconnected: stateName = "Disconnected"; break;
        case wlan_interface_state_associating: stateName = "Associating"; break;
        case wlan_interface_state_discovering: stateName = "Discovering"; break;
        case wlan_interface_state_authenticating: stateName = "Authenticating"; break;
        default: break;
    }
    std::printf("  State: %s\n", stateName);

    if (state != wlan_interface_state_connected) {
        std::printf("\n");
        return;
    }

    DWORD dataSize = 0;
    PWLAN_CONNECTION_ATTRIBUTES connection = nullptr;
    DWORD queryResult =
        WlanQueryInterface(client, &interfaceInfo.InterfaceGuid, wlan_intf_opcode_current_connection,
                           nullptr, &dataSize, reinterpret_cast<PVOID*>(&connection), nullptr);
    if (queryResult != ERROR_SUCCESS || !connection) {
        std::printf("  Connection details unavailable (error %lu)\n\n", queryResult);
        if (connection) WlanFreeMemory(connection);
        return;
    }

    const WLAN_ASSOCIATION_ATTRIBUTES& association = connection->wlanAssociationAttributes;
    std::printf("  SSID: %s\n", ssidToString(association.dot11Ssid).c_str());
    std::printf("  BSSID: %s\n", macToString(association.dot11Bssid).c_str());
    std::printf("  Profile: %s\n", toUtf8(connection->strProfileName).c_str());
    std::printf("  Network type: %s\n", bssTypeName(association.dot11BssType));
    std::printf("  Signal quality: %lu%%\n",
                static_cast<unsigned long>(association.wlanSignalQuality));
    std::printf("  Receive rate: %.1f Mbps\n", association.ulRxRate / 1000.0);
    std::printf("  Transmit rate: %.1f Mbps\n", association.ulTxRate / 1000.0);
    std::printf("  PHY: %s\n", phyTypeName(association.dot11PhyType));

    const WLAN_SECURITY_ATTRIBUTES& security = connection->wlanSecurityAttributes;
    std::printf("  Security enabled: %s\n", security.bSecurityEnabled ? "yes" : "no");
    if (security.bSecurityEnabled) {
        std::printf("  Authentication: %s\n", authAlgorithmName(security.dot11AuthAlgorithm));
        std::printf("  Cipher: %s\n", cipherAlgorithmName(security.dot11CipherAlgorithm));
    }

    PWLAN_BSS_LIST bssList = nullptr;
    DWORD bssResult =
        WlanGetNetworkBssList(client, &interfaceInfo.InterfaceGuid, nullptr, dot11_BSS_type_any,
                              FALSE, nullptr, &bssList);
    if (bssResult == ERROR_SUCCESS && bssList) {
        for (DWORD i = 0; i < bssList->dwNumberOfItems; ++i) {
            const WLAN_BSS_ENTRY& entry = bssList->wlanBssEntries[i];
            if (std::memcmp(entry.dot11Bssid, association.dot11Bssid, sizeof(DOT11_MAC_ADDRESS)) !=
                0) {
                continue;
            }
            int channel = frequencyToChannel(entry.ulChCenterFrequency / 1000);
            std::printf("  Radio: %.0f MHz", entry.ulChCenterFrequency / 1000.0);
            if (channel > 0) std::printf(" (channel %d)", channel);
            std::printf("\n");
            std::printf("  RSSI: %ld dBm\n", static_cast<long>(entry.lRssi));
            std::printf("  Beacon interval: %lu TU\n",
                        static_cast<unsigned long>(entry.usBeaconPeriod));
            break;
        }
    }
    if (bssList) WlanFreeMemory(bssList);

    printIpConfiguration(interfaceInfo.InterfaceGuid);
    std::printf("\n");
    WlanFreeMemory(connection);
}

int wmain() {
    WinsockSession winsock;
    if (!winsock.started()) {
        std::fprintf(stderr, "Cannot initialize Winsock (error %d).\n", winsock.error());
        return 1;
    }

    DWORD negotiatedVersion = 0;
    HANDLE client = nullptr;
    DWORD result = WlanOpenHandle(2, nullptr, &negotiatedVersion, &client);
    if (result != ERROR_SUCCESS) {
        std::fprintf(stderr, "Cannot open WLAN service (error %lu). Is the WLAN AutoConfig service running?\n",
                     result);
        return 1;
    }

    PWLAN_INTERFACE_INFO_LIST interfaces = nullptr;
    result = WlanEnumInterfaces(client, nullptr, &interfaces);
    if (result != ERROR_SUCCESS || !interfaces) {
        std::fprintf(stderr, "Cannot enumerate wireless interfaces (error %lu).\n", result);
        if (interfaces) WlanFreeMemory(interfaces);
        WlanCloseHandle(client, nullptr);
        return 1;
    }

    if (interfaces->dwNumberOfItems == 0) {
        std::printf("No wireless interface found.\n");
        WlanFreeMemory(interfaces);
        WlanCloseHandle(client, nullptr);
        return 0;
    }

    for (DWORD i = 0; i < interfaces->dwNumberOfItems; ++i) {
        printInterfaceInfo(client, interfaces->InterfaceInfo[i]);
    }

    WlanFreeMemory(interfaces);
    WlanCloseHandle(client, nullptr);
    return 0;
}
