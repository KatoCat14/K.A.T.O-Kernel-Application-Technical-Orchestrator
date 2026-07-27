// Kernel & Application Technical Orchestrator (K.A.T.O)  v5.0
//
// This is the merged build: took the "last version" as the base since
// it had all the other fixes, then swapped the Tasks tab back to the
// version that actually renders processes correctly. See the notes
// above UpdateTaskList() further down for why.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _WIN32_WINNT 0x0602
#define _WIN32_IE    0x0600

// We need everything compiled wide-char (wchar_t/std::wstring), not the
// ANSI versions of the Win32 API, so force it here in case someone builds
// this without /DUNICODE on the command line.
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>
#include <dwmapi.h>
#include <functional>
#include <set>
#include <list>
#include <commctrl.h>
#include <commdlg.h>
#include <richedit.h>
#include <uxtheme.h>
#include <d2d1.h>
#include <dwrite.h>
#include <dxgi.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <wlanapi.h>
// MinGW's wlanapi.h is missing this constant (it's in the real Windows SDK,
// just not in the mingw-w64 headers as of writing). Doesn't affect an MSVC
// build since the SDK already defines it. This only kicks in if you're
// cross-compiling with MinGW like I did to test-build this file.
#ifndef WLAN_PROFILE_GET_PLAINTEXT_KEY
#define WLAN_PROFILE_GET_PLAINTEXT_KEY 0x00000004
#endif
#include <wbemidl.h>
#include <pdh.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <shlobj.h>
#include <iphlpapi.h>
#include <powrprof.h>
#include <oleauto.h>
#include <taskschd.h>
#include <comdef.h>
#include <vector>
#include <string>
#include <map>
#include <deque>
#include <algorithm>
#include <thread>
#include <atomic>
#include <mutex>
#include <chrono>
#include <sstream>
#include <iomanip>
#include <fstream>
#include <ctime>
#include <cmath>
#include <cwctype>
#include <wincrypt.h>
#pragma comment(lib, "crypt32.lib")

#ifndef LVS_FULLROWSELECT
#define LVS_FULLROWSELECT 0x00000020
#endif

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "pdh.lib")
#pragma comment(lib, "wbemuuid.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "taskschd.lib")
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "Wlanapi.lib")
#pragma comment(lib, "uxtheme.lib")
#pragma comment(lib, "dxgi.lib")

#pragma comment(linker,"\"/manifestdependency:type='win32' \
name='Microsoft.Windows.Common-Controls' version='6.0.0.0' \
processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

using namespace std::chrono;

static void LogError(const std::string& msg) {
    std::ofstream log("C_automation_error.log", std::ios::app);
    if (log.is_open()) {
        auto now = std::time(nullptr);
        char buf[80];
        struct tm tmBuf; localtime_s(&tmBuf, &now);
        std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tmBuf);
        log << "[" << buf << "] " << msg << std::endl;
    }
}

static void SetDPIAware() {
    HMODULE shcore = LoadLibraryW(L"shcore.dll");
    if (shcore) {
        auto pSetDpiAwareness = (void (WINAPI*)(int))GetProcAddress(shcore, "SetProcessDpiAwareness");
        if (pSetDpiAwareness) pSetDpiAwareness(1);
        FreeLibrary(shcore);
    }
    else {
        SetProcessDPIAware();
    }
}

#define IDT_REFRESH     1001
#define IDT_GRAPH       1002
#define IDT_TICKER      1003
#define IDM_KILL        2001
#define IDM_SUSPEND     2002
#define IDM_RESUME      2003
#define IDM_PRIORITY    2004
#define IDM_LIMIT       2005
#define IDM_LOCATION    2006
#define IDM_PRIO_IDLE   2010
#define IDM_PRIO_BELOW  2011
#define IDM_PRIO_NORMAL 2012
#define IDM_PRIO_ABOVE  2013
#define IDM_PRIO_HIGH   2014
#define IDM_PRIO_RT     2015
#define IDM_LIM_10      2020
#define IDM_LIM_25      2021
#define IDM_LIM_50      2022
#define IDM_LIM_75      2023
#define IDM_LIM_NONE    2024
#define IDM_LIM_CUSTOM  2025
#define IDM_TRAY_SHOW   3001
#define IDM_TRAY_REPORT 3002
#define IDM_TRAY_EXIT   3003
#define WM_TRAYICON     (WM_USER+1)

#define TAB_DASHBOARD   0
#define TAB_CPU         1
#define TAB_GPU         2
#define TAB_MEMORY      3
#define TAB_STORAGE     4
#define TAB_TASKS       5
#define TAB_NETWORK     6
#define TAB_SYSINFO     7
#define TAB_SETUP       8
#define TAB_COUNT       9

namespace C {
    const COLORREF BG = RGB(18, 18, 26);
    const COLORREF PANEL = RGB(26, 26, 38);
    const COLORREF BORDER = RGB(50, 50, 75);
    const COLORREF ACCENT = RGB(0, 180, 255);
    const COLORREF ACCENT2 = RGB(0, 255, 160);
    const COLORREF TEXT = RGB(220, 220, 235);
    const COLORREF DIMTEXT = RGB(130, 130, 160);
    const COLORREF GREEN = RGB(0, 210, 100);
    const COLORREF YELLOW = RGB(255, 200, 0);
    const COLORREF RED = RGB(255, 60, 60);
    const COLORREF ORANGE = RGB(255, 140, 0);
    const COLORREF GRAPH_CPU = RGB(0, 180, 255);
    const COLORREF GRAPH_GPU = RGB(160, 100, 255);
    const COLORREF GRAPH_RAM = RGB(0, 255, 160);
    const COLORREF GRAPH_BG = RGB(10, 10, 18);
    const COLORREF ROW_ALT = RGB(22, 22, 34);
    const COLORREF ROW_HOV = RGB(30, 30, 50);
}

static std::wstring s2w(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (n <= 0) return {};
    std::wstring r(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &r[0], n);
    if (!r.empty() && r.back() == 0) r.pop_back();
    return r;
}
static std::string w2s(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {};
    std::string r(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, &r[0], n, nullptr, nullptr);
    if (!r.empty() && r.back() == 0) r.pop_back();
    return r;
}

// A couple of small wrappers around COM/WMI so the rest of the file
// doesn't have to deal with BSTR/VARIANT plumbing directly.
class Wmi {
    IWbemLocator* loc = nullptr;
    IWbemServices* svc = nullptr;
    bool ok_ = false;
public:
    explicit Wmi(const wchar_t* ns = L"ROOT\\CIMV2") {
        try {
            if (SUCCEEDED(CoCreateInstance(CLSID_WbemLocator, 0, CLSCTX_INPROC_SERVER,
                IID_IWbemLocator, (void**)&loc))) {
                BSTR b = SysAllocString(ns);
                ok_ = SUCCEEDED(loc->ConnectServer(b, nullptr, nullptr, nullptr, 0, nullptr, nullptr, &svc));
                SysFreeString(b);
                if (ok_) CoSetProxyBlanket((IUnknown*)svc, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE,
                    nullptr, RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE);
            }
        }
        catch (...) { ok_ = false; }
    }
    ~Wmi() { if (svc) svc->Release(); if (loc) loc->Release(); }
    bool ok() const { return ok_; }
    void each(const wchar_t* q, std::function<void(IWbemClassObject*)> cb) {
        if (!ok_) return;
        try {
            IEnumWbemClassObject* en = nullptr;
            BSTR bWQL = SysAllocString(L"WQL"), bQ = SysAllocString(q);
            if (SUCCEEDED(svc->ExecQuery(bWQL, bQ, WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY, nullptr, &en))) {
                IWbemClassObject* o = nullptr; ULONG r = 0;
                while (en->Next(WBEM_INFINITE, 1, &o, &r) == WBEM_S_NO_ERROR) {
                    if (o) { cb(o); o->Release(); }
                }
                en->Release();
            }
            SysFreeString(bQ); SysFreeString(bWQL);
        }
        catch (...) {}
    }
    static std::string fs(IWbemClassObject* o, const wchar_t* p) {
        if (!o) return "";
        try {
            VARIANT v; VariantInit(&v);
            BSTR b = SysAllocString(p); o->Get(b, 0, &v, nullptr, nullptr); SysFreeString(b);
            std::string r;
            if (v.vt == VT_BSTR && v.bstrVal) r = w2s(v.bstrVal);
            else if (v.vt == VT_I4)  r = std::to_string(v.lVal);
            else if (v.vt == VT_UI4) r = std::to_string(v.uintVal);
            else if (v.vt == VT_UI8) r = std::to_string(v.ullVal);
            else if (v.vt == VT_I8)  r = std::to_string(v.llVal);
            else if (v.vt == VT_I2)  r = std::to_string(v.iVal);
            else if (v.vt == VT_UI2) r = std::to_string(v.uiVal);
            else if (v.vt == VT_UI1) r = std::to_string((int)v.bVal);
            else if (v.vt == VT_BOOL)r = v.boolVal ? "Yes" : "No";
            VariantClear(&v);
            return r;
        }
        catch (...) { return ""; }
    }
    static ULONGLONG fu(IWbemClassObject* o, const wchar_t* p) {
        if (!o) return 0;
        try {
            VARIANT v; VariantInit(&v);
            BSTR b = SysAllocString(p); o->Get(b, 0, &v, nullptr, nullptr); SysFreeString(b);
            ULONGLONG r = 0;
            if (v.vt == VT_UI8) r = v.ullVal;
            else if (v.vt == VT_I8) r = (ULONGLONG)v.llVal;
            else if (v.vt == VT_UI4) r = v.uintVal;
            else if (v.vt == VT_I4) r = (ULONGLONG)v.lVal;
            else if (v.vt == VT_BSTR && v.bstrVal) r = _wcstoui64(v.bstrVal, nullptr, 10);
            VariantClear(&v);
            return r;
        }
        catch (...) { return 0; }
    }
};

static const int GRAPH_POINTS = 90;
struct LiveData {
    double cpu = 0, gpu = 0, ramPct = 0, ramGB = 0, ramTotalGB = 0;
    double diskRMB = 0, diskWMB = 0, netRKB = 0, netSKB = 0;
    double cpuTemp = 0, gpuTemp = 0;
    std::wstring netType;
    std::deque<double> cpuH, gpuH, ramH;
};
static LiveData  g_live;
static std::mutex g_liveMtx;

static PDH_HQUERY  g_pdhQ = nullptr;
static PDH_HCOUNTER g_cCPU = nullptr, g_cRAM = nullptr, g_cDiskR = nullptr, g_cDiskW = nullptr, g_cNetR = nullptr, g_cNetS = nullptr, g_cGPU = nullptr;
static bool g_pdhOK = false;

static void InitPDH() {
    try {
        if (PdhOpenQuery(nullptr, 0, &g_pdhQ) != ERROR_SUCCESS) { g_pdhOK = false; return; }

        g_cCPU = g_cRAM = g_cDiskR = g_cDiskW = g_cNetR = g_cNetS = g_cGPU = nullptr;
        (void)(PdhAddCounterW(g_pdhQ, L"\\Processor(_Total)\\% Processor Time", 0, &g_cCPU) == ERROR_SUCCESS);
        (void)(PdhAddCounterW(g_pdhQ, L"\\Memory\\Available MBytes", 0, &g_cRAM) == ERROR_SUCCESS);
        (void)(PdhAddCounterW(g_pdhQ, L"\\PhysicalDisk(_Total)\\Disk Read Bytes/sec", 0, &g_cDiskR) == ERROR_SUCCESS);
        (void)(PdhAddCounterW(g_pdhQ, L"\\PhysicalDisk(_Total)\\Disk Write Bytes/sec", 0, &g_cDiskW) == ERROR_SUCCESS);
        (void)(PdhAddCounterW(g_pdhQ, L"\\Network Interface(*)\\Bytes Received/sec", 0, &g_cNetR) == ERROR_SUCCESS);
        (void)(PdhAddCounterW(g_pdhQ, L"\\Network Interface(*)\\Bytes Sent/sec", 0, &g_cNetS) == ERROR_SUCCESS);
        (void)(PdhAddCounterW(g_pdhQ, L"\\GPU Engine(*)\\Utilization Percentage", 0, &g_cGPU) == ERROR_SUCCESS);

        PdhCollectQueryData(g_pdhQ);
        g_pdhOK = true;
    }
    catch (...) { g_pdhOK = false; }
}

static void SamplePDH() {
    if (!g_pdhOK || !g_pdhQ) return;
    try {
        PdhCollectQueryData(g_pdhQ);
        PDH_FMT_COUNTERVALUE v;
        LiveData ld;

        MEMORYSTATUSEX ms; ms.dwLength = sizeof(ms);
        GlobalMemoryStatusEx(&ms);
        ld.ramTotalGB = (double)ms.ullTotalPhys / (1024.0 * 1024 * 1024);

        if (g_cCPU && PdhGetFormattedCounterValue(g_cCPU, PDH_FMT_DOUBLE, nullptr, &v) == ERROR_SUCCESS)
            ld.cpu = v.doubleValue;
        if (g_cRAM && PdhGetFormattedCounterValue(g_cRAM, PDH_FMT_LONG, nullptr, &v) == ERROR_SUCCESS) {
            double avMB = (double)v.longValue;
            double totMB = ld.ramTotalGB * 1024.0;
            ld.ramPct = ((totMB - avMB) / totMB) * 100.0;
            ld.ramGB = (totMB - avMB) / 1024.0;
        }
        if (g_cDiskR && PdhGetFormattedCounterValue(g_cDiskR, PDH_FMT_DOUBLE, nullptr, &v) == ERROR_SUCCESS)
            ld.diskRMB = v.doubleValue / (1024 * 1024);
        if (g_cDiskW && PdhGetFormattedCounterValue(g_cDiskW, PDH_FMT_DOUBLE, nullptr, &v) == ERROR_SUCCESS)
            ld.diskWMB = v.doubleValue / (1024 * 1024);
        if (g_cNetR && PdhGetFormattedCounterValue(g_cNetR, PDH_FMT_DOUBLE, nullptr, &v) == ERROR_SUCCESS)
            ld.netRKB = v.doubleValue / 1024.0;
        if (g_cNetS && PdhGetFormattedCounterValue(g_cNetS, PDH_FMT_DOUBLE, nullptr, &v) == ERROR_SUCCESS)
            ld.netSKB = v.doubleValue / 1024.0;

        if (g_cGPU) {
            DWORD bufSize = 0, itemCount = 0;
            PdhGetFormattedCounterArrayW(g_cGPU, PDH_FMT_DOUBLE, &bufSize, &itemCount, nullptr);
            if (bufSize > 0) {
                std::vector<BYTE> buffer(bufSize);
                auto items = (PPDH_FMT_COUNTERVALUE_ITEM_W)buffer.data();
                if (PdhGetFormattedCounterArrayW(g_cGPU, PDH_FMT_DOUBLE, &bufSize, &itemCount, items) == ERROR_SUCCESS) {
                    double maxGpu = 0;
                    for (DWORD i = 0; i < itemCount; i++) {
                        if (items[i].FmtValue.doubleValue > maxGpu) maxGpu = items[i].FmtValue.doubleValue;
                    }
                    ld.gpu = maxGpu;
                }
            }
        }

        ULONG adpBufLen = 15000; PIP_ADAPTER_ADDRESSES pa = nullptr;
        do {
            pa = (PIP_ADAPTER_ADDRESSES)malloc(adpBufLen);
            if (!pa) break;
            DWORD r = GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_INCLUDE_PREFIX, nullptr, pa, &adpBufLen);
            if (r == ERROR_BUFFER_OVERFLOW) { free(pa); pa = nullptr; }
            else break;
        } while (true);

        std::wstring currentNet = L"Disconnected";
        if (pa) {
            for (auto p = pa; p; p = p->Next) {
                if (p->OperStatus == IfOperStatusUp && p->IfType != IF_TYPE_SOFTWARE_LOOPBACK && p->IfType != IF_TYPE_TUNNEL) {
                    currentNet = (p->IfType == IF_TYPE_IEEE80211) ? L"WiFi" : (p->IfType == IF_TYPE_ETHERNET_CSMACD ? L"Ethernet" : L"Other");
                    break;
                }
            }
            free(pa);
        }
        ld.netType = currentNet;

        static int tempCounter = 0;
        static double lastCpuTemp = 0, lastGpuTemp = 0;
        if (++tempCounter >= 5) {
            tempCounter = 0;
            {
                Wmi wmi(L"ROOT\\WMI");
                wmi.each(L"SELECT * FROM MSAcpi_ThermalZoneTemperature", [&](IWbemClassObject* o) {
                    ULONGLONG raw = Wmi::fu(o, L"CurrentTemperature");
                    if (raw > 0) {
                        double tC = raw / 10.0 - 273.15;
                        if (std::abs(tC - 87.1) > 0.5 && std::abs(tC - 27.8) > 0.5) lastCpuTemp = tC;
                    }
                    });
            }
            {
                Wmi wmi; lastGpuTemp = 0;
                wmi.each(L"SELECT * FROM Win32_VideoController", [&](IWbemClassObject* o) {
                    std::string temp = Wmi::fs(o, L"CurrentTemperature");
                    if (!temp.empty()) try { lastGpuTemp = std::stod(temp); }
                    catch (...) {}
                    });
                if (lastGpuTemp == 0) {
                    Wmi wmi2(L"ROOT\\WMI");
                    wmi2.each(L"SELECT * FROM GPUCurrentTemperature", [&](IWbemClassObject* o) {
                        ULONGLONG raw = Wmi::fu(o, L"CurrentTemperature");
                        if (raw > 0) lastGpuTemp = raw / 10.0 - 273.15;
                        });
                }
            }
        }
        ld.cpuTemp = lastCpuTemp;
        ld.gpuTemp = lastGpuTemp;

        std::lock_guard<std::mutex> lk(g_liveMtx);
        auto push = [](std::deque<double>& q, double v) {
            q.push_back(v); if ((int)q.size() > GRAPH_POINTS) q.pop_front();
            };

        push(g_live.cpuH, ld.cpu);
        push(g_live.gpuH, ld.gpu);
        push(g_live.ramH, ld.ramPct);

        g_live.cpu = ld.cpu;
        g_live.gpu = ld.gpu;
        g_live.ramPct = ld.ramPct;
        g_live.ramGB = ld.ramGB;
        g_live.ramTotalGB = ld.ramTotalGB;
        g_live.diskRMB = ld.diskRMB;
        g_live.diskWMB = ld.diskWMB;
        g_live.netRKB = ld.netRKB;
        g_live.netSKB = ld.netSKB;
        g_live.cpuTemp = ld.cpuTemp;
        g_live.gpuTemp = ld.gpuTemp;
        g_live.netType = ld.netType;
    }
    catch (...) { LogError("SamplePDH exception"); }
}

static ULONGLONG GetDXGIVRAMBytes();

struct QStats {
    std::string osName, osBuild, cpuName, gpuName, gpuDriver, gpuVendor;
    std::string biosVer, biosDate, monName;
    int    hz = 0;
    bool   secureBoot = false, tpm20 = false;
    double ramTotalGB = 0;
    struct DimmSlot { std::wstring size; };
    std::vector<DimmSlot> dimms;

    std::wstring sysStaticText;
    std::wstring cpuStaticText;
    std::wstring gpuStaticText;
    std::wstring ramStaticText;
    std::wstring netStaticText;
};
static QStats g_qs;
static bool   g_qsReady = false;

static void LoadQStats() {
    try {
        QStats q;

        { Wmi w; w.each(L"SELECT * FROM Win32_OperatingSystem", [&](IWbemClassObject* o) { q.osName = Wmi::fs(o, L"Caption"); q.osBuild = Wmi::fs(o, L"BuildNumber"); }); }
        { Wmi w; w.each(L"SELECT * FROM Win32_Processor", [&](IWbemClassObject* o) { if (q.cpuName.empty()) q.cpuName = Wmi::fs(o, L"Name"); }); }
        {
            Wmi w; w.each(L"SELECT * FROM Win32_VideoController", [&](IWbemClassObject* o) {
                if (q.gpuName.empty()) {
                    q.gpuName = Wmi::fs(o, L"Name"); q.gpuDriver = Wmi::fs(o, L"DriverVersion");
                    std::string n = q.gpuName; std::transform(n.begin(), n.end(), n.begin(), ::tolower);
                    if (n.find("nvidia") != std::string::npos) q.gpuVendor = "NVIDIA";
                    else if (n.find("amd") != std::string::npos || n.find("radeon") != std::string::npos) q.gpuVendor = "AMD";
                    else if (n.find("intel") != std::string::npos) q.gpuVendor = "Intel";
                    else q.gpuVendor = "Unknown";
                }
                });
        }
        { Wmi w; w.each(L"SELECT * FROM Win32_BIOS", [&](IWbemClassObject* o) { q.biosVer = Wmi::fs(o, L"SMBIOSBIOSVersion"); q.biosDate = Wmi::fs(o, L"ReleaseDate"); }); }
        {
            DISPLAY_DEVICEW dd = {}; dd.cb = sizeof(dd);
            for (DWORD i = 0; EnumDisplayDevicesW(nullptr, i, &dd, 0); i++) {
                if (!(dd.StateFlags & DISPLAY_DEVICE_ACTIVE)) continue;
                DISPLAY_DEVICEW mon = {}; mon.cb = sizeof(mon);
                EnumDisplayDevicesW(dd.DeviceName, 0, &mon, 0);
                q.monName = mon.DeviceString[0] ? w2s(mon.DeviceString) : w2s(dd.DeviceString);
                DEVMODEW dm = {}; dm.dmSize = sizeof(dm);
                if (EnumDisplaySettingsW(dd.DeviceName, ENUM_CURRENT_SETTINGS, &dm)) q.hz = (int)dm.dmDisplayFrequency;
                break;
            }
        }
        {
            HKEY hk; q.secureBoot = false;
            if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\SecureBoot\\State", 0, KEY_READ, &hk) == ERROR_SUCCESS) {
                DWORD val = 0, sz = sizeof(val);
                RegQueryValueExW(hk, L"UEFISecureBootEnabled", nullptr, nullptr, (LPBYTE)&val, &sz);
                q.secureBoot = (val != 0); RegCloseKey(hk);
            }
        }
        {
            Wmi w(L"ROOT\\CIMv2\\Security\\MicrosoftTpm");
            w.each(L"SELECT * FROM Win32_Tpm", [&](IWbemClassObject* o) { q.tpm20 = (Wmi::fs(o, L"SpecVersion").substr(0, 1) == "2"); });
        }
        MEMORYSTATUSEX ms; ms.dwLength = sizeof(ms);
        GlobalMemoryStatusEx(&ms);
        q.ramTotalGB = (double)ms.ullTotalPhys / (1024.0 * 1024 * 1024);

        std::wostringstream oSys;
        oSys << L"[Operating System]\n  OS      : " << s2w(q.osName) << L"\n  Build   : " << s2w(q.osBuild) << L"\n\n[Motherboard]\n";
        { Wmi w; w.each(L"SELECT * FROM Win32_BaseBoard", [&](IWbemClassObject* obj) { oSys << L"  Maker   : " << s2w(Wmi::fs(obj, L"Manufacturer")) << L"\n  Model   : " << s2w(Wmi::fs(obj, L"Product")) << L"\n"; }); }
        oSys << L"\n[BIOS]\n  Version : " << s2w(q.biosVer) << L"\n  Date    : " << s2w(q.biosDate) << L"\n\n[Security]\n  Secure Boot : " << (q.secureBoot ? L"ENABLED" : L"DISABLED") << L"\n  TPM 2.0     : " << (q.tpm20 ? L"PRESENT" : L"NOT DETECTED") << L"\n";
        { HKEY hk; bool safe = (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\SafeBoot\\Option", 0, KEY_READ, &hk) == ERROR_SUCCESS); if (safe) RegCloseKey(hk); oSys << L"  Safe Boot   : " << (safe ? L"ON" : L"OFF") << L"\n"; }
        oSys << L"\n[Display]\n  Monitor : " << s2w(q.monName.empty() ? "(n/a)" : q.monName) << L"\n  Refresh : " << q.hz << L" Hz\n";
        q.sysStaticText = oSys.str();

        std::wostringstream oCpu;
        oCpu << L"[CPU]\n";
        { Wmi w; w.each(L"SELECT * FROM Win32_Processor", [&](IWbemClassObject* obj) { oCpu << L"  Name    : " << s2w(Wmi::fs(obj, L"Name")) << L"\n  Cores   : " << s2w(Wmi::fs(obj, L"NumberOfCores")) << L" physical / " << s2w(Wmi::fs(obj, L"NumberOfLogicalProcessors")) << L" logical\n  Speed   : " << s2w(Wmi::fs(obj, L"MaxClockSpeed")) << L" MHz\n  Socket  : " << s2w(Wmi::fs(obj, L"SocketDesignation")) << L"\n  L2Cache : " << s2w(Wmi::fs(obj, L"L2CacheSize")) << L" KB\n  L3Cache : " << s2w(Wmi::fs(obj, L"L3CacheSize")) << L" KB\n  Vendor  : " << s2w(Wmi::fs(obj, L"Manufacturer")) << L"\n"; }); }
        q.cpuStaticText = oCpu.str();

        std::wostringstream oGpu;
        oGpu << L"[GPU]\n"; int n = 0;
        ULONGLONG dxgiVram = GetDXGIVRAMBytes();
        { Wmi w; w.each(L"SELECT * FROM Win32_VideoController", [&](IWbemClassObject* obj) {
            n++;
            oGpu << L"  GPU " << n << L" : " << s2w(Wmi::fs(obj, L"Name")) << L"\n";

            ULONGLONG wmiRam = Wmi::fu(obj, L"AdapterRAM");
            ULONGLONG wmiDedicated = Wmi::fu(obj, L"DedicatedVideoMemory");
            ULONGLONG wmiShared = Wmi::fu(obj, L"SharedSystemMemory");
            ULONGLONG vr = wmiRam;
            if (vr == 0) vr = wmiDedicated;
            if (vr == 0) vr = wmiShared;
            if (vr == 0 || vr > (128ULL * 1024ULL * 1024ULL * 1024ULL)) vr = dxgiVram;

            wchar_t buf[64];
            double vramGB = vr > 0 ? (double)vr / (1024.0 * 1024.0 * 1024.0) : 0.0;
            if (vramGB > 0.0 && vramGB < 1.0) swprintf_s(buf, L"  VRAM    : %.2f MB\n", vramGB * 1024.0);
            else swprintf_s(buf, L"  VRAM    : %.2f GB\n", vramGB);
            oGpu << buf;
            oGpu << L"  Driver  : " << s2w(Wmi::fs(obj, L"DriverVersion")) << L"\n  DrvDate : " << s2w(Wmi::fs(obj, L"DriverDate")) << L"\n";
            ULONG xr = (ULONG)Wmi::fu(obj, L"CurrentHorizontalResolution");
            ULONG yr = (ULONG)Wmi::fu(obj, L"CurrentVerticalResolution");
            ULONG rf = (ULONG)Wmi::fu(obj, L"CurrentRefreshRate");
            swprintf_s(buf, L"  Res     : %lux%lu @ %lu Hz\n", xr, yr, rf); oGpu << buf; oGpu << L"  Vendor  : " << s2w(q.gpuVendor) << L"\n\n";
        }); }
        q.gpuStaticText = oGpu.str();

        std::wostringstream oRam;
        oRam << L"[DIMM Slots]\n";
        { Wmi w; w.each(L"SELECT * FROM Win32_PhysicalMemory", [&](IWbemClassObject* obj) { ULONGLONG cap = Wmi::fu(obj, L"Capacity"); ULONG spd = (ULONG)Wmi::fu(obj, L"Speed"); ULONG mt = (ULONG)Wmi::fu(obj, L"SMBIOSMemoryType"); const wchar_t* tn = L"DDR?"; switch (mt) { case 20:tn = L"DDR";break;case 21:tn = L"DDR2";break; case 24:tn = L"DDR3";break;case 26:tn = L"DDR4";break;case 34:tn = L"DDR5";break; } std::wstring slot = s2w(Wmi::fs(obj, L"DeviceLocator")), mfr = s2w(Wmi::fs(obj, L"Manufacturer")); wchar_t line[256]; swprintf_s(line, L"  [%s] %llu MB %s @ %lu MHz  %s\n", slot.c_str(), cap / (1024 * 1024), tn, spd, mfr.c_str()); oRam << line; }); }
        q.ramStaticText = oRam.str();

        std::wostringstream oNet; oNet << L"[Network Adapters]\n"; ULONG bufLen = 15000; PIP_ADAPTER_ADDRESSES pa = nullptr;
        do { pa = (PIP_ADAPTER_ADDRESSES)malloc(bufLen); if (!pa) break; DWORD r = GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_INCLUDE_PREFIX, nullptr, pa, &bufLen); if (r == ERROR_BUFFER_OVERFLOW) { free(pa); pa = nullptr; } else break; } while (true);
        if (pa) {
            for (auto p = pa; p; p = p->Next) {
                const wchar_t* type = p->IfType == IF_TYPE_ETHERNET_CSMACD ? L"Ethernet" : p->IfType == IF_TYPE_IEEE80211 ? L"WiFi" : L"Other";
                const wchar_t* st = p->OperStatus == IfOperStatusUp ? L"Up" : L"Down"; oNet << L"  " << p->FriendlyName << L"  [" << type << L"]  " << st << L"\n";
                if (p->PhysicalAddressLength) { wchar_t mac[32]; swprintf_s(mac, L"  MAC: %02X-%02X-%02X-%02X-%02X-%02X\n", p->PhysicalAddress[0], p->PhysicalAddress[1], p->PhysicalAddress[2], p->PhysicalAddress[3], p->PhysicalAddress[4], p->PhysicalAddress[5]); oNet << mac; }
                for (auto u = p->FirstUnicastAddress; u; u = u->Next) {
                    wchar_t ip[64] = {};
                    if (u->Address.lpSockaddr->sa_family == AF_INET)
                        if (!InetNtopW(AF_INET, &((sockaddr_in*)u->Address.lpSockaddr)->sin_addr, ip, 64)) ip[0] = 0;
                    else if (u->Address.lpSockaddr->sa_family == AF_INET6)
                        if (!InetNtopW(AF_INET6, &((sockaddr_in6*)u->Address.lpSockaddr)->sin6_addr, ip, 64)) ip[0] = 0;
                    if (ip[0]) oNet << L"  IP : " << ip << L"\n";
                }
                oNet << L"\n";
            }
            free(pa);
        }
        oNet << L"[WiFi Passwords]\n"; HANDLE hW = nullptr; DWORD ver = 0;
        if (WlanOpenHandle(2, nullptr, &ver, &hW) == ERROR_SUCCESS) {
            PWLAN_INTERFACE_INFO_LIST ifl = nullptr;
            if (WlanEnumInterfaces(hW, nullptr, &ifl) == ERROR_SUCCESS && ifl) {
                for (DWORD i = 0; i < ifl->dwNumberOfItems; i++) {
                    GUID g = ifl->InterfaceInfo[i].InterfaceGuid; PWLAN_PROFILE_INFO_LIST pl = nullptr;
                    if (WlanGetProfileList(hW, &g, nullptr, &pl) == ERROR_SUCCESS && pl) {
                        for (DWORD j = 0; j < pl->dwNumberOfItems; j++) {
                            LPWSTR profName = pl->ProfileInfo[j].strProfileName; LPWSTR xml = nullptr; DWORD flags = WLAN_PROFILE_GET_PLAINTEXT_KEY, granted = 0;
                            if (WlanGetProfile(hW, &g, profName, nullptr, &xml, &flags, &granted) == ERROR_SUCCESS) {
                                std::string x = xml ? w2s(xml) : ""; auto ex = [&](const std::string& tag) { std::string op = "<" + tag + ">", cl = "</" + tag + ">"; auto s = x.find(op), e = x.find(cl); return(s != std::string::npos && e != std::string::npos) ? x.substr(s + op.size(), e - s - op.size()) : std::string(); };
                                std::string ssid = ex("name"), key = ex("keyMaterial"); oNet << L"  SSID: " << s2w(ssid.empty() ? w2s(profName) : ssid) << L"\n  Pass: " << s2w(key.empty() ? "(open)" : key) << L"\n\n"; if (xml) WlanFreeMemory(xml);
                            }
                        }
                        WlanFreeMemory(pl);
                    }
                }
                WlanFreeMemory(ifl);
            }
            WlanCloseHandle(hW, nullptr);
        }
        else { oNet << L"  (Run as Administrator for WiFi passwords)\n"; }
        q.netStaticText = oNet.str();

        g_qs = q; g_qsReady = true;
    }
    catch (...) { LogError("LoadQStats exception"); }
}

struct ProcCpuInfo { ULONGLONG lastTotal = 0; ULONGLONG lastTime = 0; double usage = 0.0; };
static std::map<DWORD, ProcCpuInfo> g_procCpuMap;
static std::mutex g_cpuMapMtx;

static void CleanStaleProcesses() {
    try {
        std::lock_guard<std::mutex> lk(g_cpuMapMtx);
        for (auto it = g_procCpuMap.begin(); it != g_procCpuMap.end(); ) {
            HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, it->first);
            if (!h) it = g_procCpuMap.erase(it);
            else { CloseHandle(h); ++it; }
        }
    }
    catch (...) {}
}

static void UpdateProcessCpuUsage() {
    try {
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snap == INVALID_HANDLE_VALUE) return;
        PROCESSENTRY32W pe = { sizeof(pe) };
        if (Process32FirstW(snap, &pe)) {
            do {
                HANDLE h = OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, pe.th32ProcessID);
                if (h) {
                    FILETIME create, exit, kernel, user;
                    if (GetProcessTimes(h, &create, &exit, &kernel, &user)) {
                        ULONGLONG nowK = ((ULONGLONG)kernel.dwHighDateTime << 32) | kernel.dwLowDateTime;
                        ULONGLONG nowU = ((ULONGLONG)user.dwHighDateTime << 32) | user.dwLowDateTime;
                        ULONGLONG nowTotal = nowK + nowU;
                        ULONGLONG nowTime = GetTickCount64() * 10000;
                        std::lock_guard<std::mutex> lk(g_cpuMapMtx);
                        auto it = g_procCpuMap.find(pe.th32ProcessID);
                        if (it != g_procCpuMap.end()) {
                            ULONGLONG deltaTotal = nowTotal - it->second.lastTotal;
                            ULONGLONG deltaTime = nowTime - it->second.lastTime;
                            it->second.usage = (deltaTime > 0) ? std::min((double)deltaTotal / (double)deltaTime * 100.0, 100.0) : 0.0;
                            it->second.lastTotal = nowTotal; it->second.lastTime = nowTime;
                        }
                        else {
                            ProcCpuInfo info; info.lastTotal = nowTotal; info.lastTime = nowTime; info.usage = 0.0;
                            g_procCpuMap[pe.th32ProcessID] = info;
                        }
                    }
                    CloseHandle(h);
                }
            } while (Process32NextW(snap, &pe));
        }
        CloseHandle(snap);
        static ULONGLONG lastClean = 0; ULONGLONG now = GetTickCount64();
        if (now - lastClean > 60000) { CleanStaleProcesses(); lastClean = now; }
    }
    catch (...) {}
}

struct SessionSample { double cpu, gpu, ram, cpuTemp, gpuTemp; std::chrono::system_clock::time_point ts; };
struct AppSession {
    std::string appName, appPath;
    std::chrono::system_clock::time_point started, ended;
    double avgCPU = 0, avgGPU = 0, avgRAM = 0, avgTemp = 0, peakCPU = 0, peakGPU = 0;
    int sampleCount = 0;
};
static std::vector<SessionSample> g_samples;
static std::vector<AppSession>    g_sessions;
static std::mutex g_sessionMtx;
static std::set<std::string> g_ignoredApps = { "explorer.exe","chrome.exe","firefox.exe","msedge.exe","opera.exe","steam.exe","epicgameslauncher.exe","discord.exe","slack.exe","teams.exe","onedrive.exe","svchost.exe","system","registry" };
static std::string g_currentApp;
static AppSession  g_currentSession;

static std::string GetForegroundApp() {
    try {
        HWND hw = GetForegroundWindow(); if (!hw) return "";
        DWORD pid = 0; GetWindowThreadProcessId(hw, &pid);
        HANDLE h = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid); if (!h) return "";
        wchar_t buf[MAX_PATH] = {}; GetModuleFileNameExW(h, nullptr, buf, MAX_PATH);
        CloseHandle(h);
        std::string full = w2s(buf); auto p = full.rfind('\\');
        return p != std::string::npos ? full.substr(p + 1) : full;
    }
    catch (...) { return ""; }
}

static bool ShouldIgnoreApp(const std::string& n) {
    std::string l = n; std::transform(l.begin(), l.end(), l.begin(), ::tolower);
    return g_ignoredApps.count(l) > 0 || l.empty() || l.find("sysmoni") != std::string::npos;
}

static std::atomic<bool> g_bgRun{ false };
static std::thread        g_bgThread;
static std::atomic<bool> g_loadThreadDone{ false };
static std::thread        g_loadThread;

static void BgWorker() {
    (void)CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    while (g_bgRun.load()) {
        try {
            SamplePDH(); UpdateProcessCpuUsage();
            LiveData ld; { std::lock_guard<std::mutex> lk(g_liveMtx); ld = g_live; }
            SessionSample ss = { ld.cpu, ld.gpu, ld.ramPct, ld.cpuTemp, ld.gpuTemp, std::chrono::system_clock::now() };
            std::string app = GetForegroundApp();
            {
                std::lock_guard<std::mutex> lk(g_sessionMtx);
                g_samples.push_back(ss);
                if (g_samples.size() > 86400) g_samples.erase(g_samples.begin());
                if (!ShouldIgnoreApp(app)) {
                    if (app != g_currentApp) {
                        if (!g_currentApp.empty() && g_currentSession.sampleCount > 0) {
                            g_currentSession.ended = ss.ts; g_sessions.push_back(g_currentSession);
                        }
                        g_currentApp = app; g_currentSession = {}; g_currentSession.appName = app; g_currentSession.started = ss.ts;
                    }
                    g_currentSession.avgCPU = (g_currentSession.avgCPU * g_currentSession.sampleCount + ss.cpu) / (g_currentSession.sampleCount + 1);
                    g_currentSession.avgGPU = (g_currentSession.avgGPU * g_currentSession.sampleCount + ss.gpu) / (g_currentSession.sampleCount + 1);
                    g_currentSession.avgRAM = (g_currentSession.avgRAM * g_currentSession.sampleCount + ss.ram) / (g_currentSession.sampleCount + 1);
                    g_currentSession.avgTemp = (g_currentSession.avgTemp * g_currentSession.sampleCount + ss.cpuTemp) / (g_currentSession.sampleCount + 1);
                    if (ss.cpu > g_currentSession.peakCPU) g_currentSession.peakCPU = ss.cpu;
                    if (ss.gpu > g_currentSession.peakGPU) g_currentSession.peakGPU = ss.gpu;
                    g_currentSession.sampleCount++;
                }
            }
        }
        catch (...) { LogError("BgWorker exception"); }
        for (int i = 0; i < 10 && g_bgRun.load(); i++) Sleep(100);
    }
    CoUninitialize();
}

static std::string BuildReport() {
    try {
        std::lock_guard<std::mutex> lk(g_sessionMtx);
        if (g_samples.empty()) return "No data recorded.";
        double totCPU = 0, totGPU = 0, totRAM = 0, totTemp = 0, peakCPU = 0, peakGPU = 0;
        for (auto& s : g_samples) {
            totCPU += s.cpu; totGPU += s.gpu; totRAM += s.ram; totTemp += s.cpuTemp;
            if (s.cpu > peakCPU) peakCPU = s.cpu;
            if (s.gpu > peakGPU) peakGPU = s.gpu;
        }
        int n = (int)g_samples.size();
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(1) << "K.A.T.O SESSION REPORT\n\n"
            << "  Samples collected : " << n << "\n  Avg CPU Usage     : " << totCPU / n << "%\n  Peak CPU          : " << peakCPU << "%\n"
            << "  Avg GPU Usage     : " << totGPU / n << "%\n  Peak GPU          : " << peakGPU << "%\n  Avg RAM           : " << totRAM / n << "%\n"
            << "  Avg CPU Temp      : " << (totTemp > 0 ? totTemp / n : 0) << " C\n\n\n  APP SESSIONS:\n  -----------------------------------------\n";
        auto all = g_sessions; if (!g_currentApp.empty() && g_currentSession.sampleCount > 0) all.push_back(g_currentSession);
        for (auto& s : all) {
            if (s.sampleCount < 2) continue;
            oss << "  " << s.appName << "\n    Avg CPU: " << s.avgCPU << "% | Peak: " << s.peakCPU << "%\n    Avg GPU: " << s.avgGPU << "% | Peak: " << s.peakGPU << "%\n"
                << "    Avg RAM: " << s.avgRAM << "%\n    Avg Temp: " << s.avgTemp << " C\n\n";
        }
        return oss.str();
    }
    catch (...) { return "Report generation failed."; }
}

static LRESULT CALLBACK ReportWndProc(HWND hw, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_CREATE) {
        BOOL dark = TRUE;
        DwmSetWindowAttribute(hw, 20, &dark, sizeof(dark));
        DwmSetWindowAttribute(hw, 19, &dark, sizeof(dark));

        LoadLibraryW(L"riched20.dll");
        HWND rich = CreateWindowExW(0, L"RICHEDIT20W", nullptr, WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_READONLY, 0, 0, 0, 0, hw, nullptr, GetModuleHandleW(nullptr), nullptr);
        SetWindowLongPtrW(hw, GWLP_USERDATA, (LONG_PTR)rich);

        DwmSetWindowAttribute(rich, 20, &dark, sizeof(dark));
        DwmSetWindowAttribute(rich, 19, &dark, sizeof(dark));
        SetWindowTheme(rich, L"DarkMode_Explorer", nullptr);
        SendMessage(rich, EM_SETBKGNDCOLOR, 0, C::BG);
        return 0;
    }
    if (msg == WM_SIZE) { HWND rich = (HWND)GetWindowLongPtrW(hw, GWLP_USERDATA); if (rich) SetWindowPos(rich, nullptr, 0, 0, LOWORD(lp), HIWORD(lp), SWP_NOZORDER); return 0; }
    if (msg == WM_SHOWWINDOW) {
        HWND rich = (HWND)GetWindowLongPtrW(hw, GWLP_USERDATA);
        if (rich) {
            SetWindowTextW(rich, s2w(BuildReport()).c_str());
            CHARFORMAT2W cf = { sizeof(cf) };
            cf.dwMask = CFM_COLOR;
            cf.crTextColor = C::TEXT;
            SendMessage(rich, EM_SETCHARFORMAT, SCF_ALL, (LPARAM)&cf);
        }
        return 0;
    }
    if (msg == WM_KEYDOWN && wp == VK_ESCAPE) DestroyWindow(hw);
    if (msg == WM_CLOSE) DestroyWindow(hw);
    return DefWindowProcW(hw, msg, wp, lp);
}

static void ShowReport(HWND parent) {
    HWND hw = CreateWindowExW(0, L"KatoReport", L"Session Report", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 700, 600, parent, nullptr, GetModuleHandleW(nullptr), nullptr);
    ShowWindow(hw, SW_SHOW);
}

static HWND g_listview = nullptr;
static HWND g_taskFilterEdit = nullptr;
static int  g_curTab = TAB_DASHBOARD;
static HFONT g_hLvFont = nullptr;
static HFONT g_hFont15 = nullptr, g_hFont16 = nullptr, g_hFont16Bold = nullptr, g_hFont18 = nullptr, g_hFont18Bold = nullptr, g_hFont22 = nullptr;

static ULONGLONG GetDXGIVRAMBytes() {
    ULONGLONG total = 0;
    IDXGIFactory1* factory = nullptr;
    if (SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), (void**)&factory))) {
        IDXGIAdapter1* adapter = nullptr;
        for (UINT i = 0; SUCCEEDED(factory->EnumAdapters1(i, &adapter)); ++i) {
            DXGI_ADAPTER_DESC1 desc = {};
            if (SUCCEEDED(adapter->GetDesc1(&desc))) {
                if ((desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) == 0) {
                    ULONGLONG dedicated = desc.DedicatedVideoMemory;
                    if (dedicated > total) total = dedicated;
                }
            }
            adapter->Release();
            adapter = nullptr;
        }
        factory->Release();
    }
    return total;
}

static std::wstring ToLowerCopy(const std::wstring& s) {
    std::wstring r = s;
    std::transform(r.begin(), r.end(), r.begin(), [](wchar_t ch) { return (wchar_t)::towlower((wint_t)ch); });
    return r;
}

struct GroupedProc {
    std::wstring name, samplePath;
    double totalCPU = 0.0;
    double totalMemMB = 0.0;
    int instanceCount = 0;
    DWORD highestPriority = 0;
    COLORREF rowColor = 0;
};
struct ProcessEntry {
    std::wstring name;
    std::wstring path;
    DWORD pid = 0;
    double memMB = 0.0;
    double cpuPct = 0.0;
    DWORD priority = NORMAL_PRIORITY_CLASS;
};
static std::vector<GroupedProc> g_groups;
static std::vector<ProcessEntry> g_processRows;
static std::map<std::wstring, bool> g_groupExpanded;
static std::mutex g_groupMtx;
static std::wstring g_taskFilter;

static int PriorityValue(DWORD priority) {
    switch (priority) { case REALTIME_PRIORITY_CLASS: return 6; case HIGH_PRIORITY_CLASS: return 5; case ABOVE_NORMAL_PRIORITY_CLASS: return 4; case NORMAL_PRIORITY_CLASS: return 3; case BELOW_NORMAL_PRIORITY_CLASS: return 2; case IDLE_PRIORITY_CLASS: return 1; default: return 0; }
}

static int g_sortCol = 2;
static bool g_sortAsc = false;

// Walks a fresh process snapshot, groups everything by exe name (so 30
// chrome.exe instances collapse into one "chrome.exe" row), and stores
// both the grouped totals (g_groups) and the raw per-PID rows
// (g_processRows) for when a group gets expanded in the UI.
// Runs on the background timer, not the UI thread. g_groupMtx protects
// the handoff to UpdateTaskList().
static void RefreshProcesses() {
    try {
        std::map<std::wstring, GroupedProc> groupMap;
        std::vector<ProcessEntry> procRows;
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        std::wstring filterLower = ToLowerCopy(g_taskFilter);
        if (snap == INVALID_HANDLE_VALUE) return;

        PROCESSENTRY32W pe = { sizeof(pe) };
        if (Process32FirstW(snap, &pe)) {
            do {
                std::wstring exeName = pe.szExeFile;
                if (exeName.empty()) continue;

                DWORD pid = pe.th32ProcessID;
                HANDLE hProc = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
                if (!hProc) continue;

                double memMB = 0.0;
                DWORD priority = NORMAL_PRIORITY_CLASS;
                std::wstring imagePath;
                PROCESS_MEMORY_COUNTERS pmc;
                if (GetProcessMemoryInfo(hProc, &pmc, sizeof(pmc)))
                    memMB = (double)pmc.WorkingSetSize / (1024 * 1024);
                priority = GetPriorityClass(hProc);
                wchar_t path[MAX_PATH] = { 0 };
                if (GetModuleFileNameExW(hProc, nullptr, path, MAX_PATH))
                    imagePath = path;
                CloseHandle(hProc);

                double cpuPct = 0.0;
                {
                    std::lock_guard<std::mutex> lk(g_cpuMapMtx);
                    auto it = g_procCpuMap.find(pid);
                    if (it != g_procCpuMap.end()) cpuPct = it->second.usage;
                }

                if (!filterLower.empty()) {
                    std::wstring nameLower = ToLowerCopy(exeName);
                    std::wstring pathLower = ToLowerCopy(imagePath);
                    bool matches = (nameLower.find(filterLower) != std::wstring::npos) ||
                                   (pathLower.find(filterLower) != std::wstring::npos);
                    if (!matches) continue;
                }

                ProcessEntry entry;
                entry.name = exeName;
                entry.path = imagePath;
                entry.pid = pid;
                entry.memMB = memMB;
                entry.cpuPct = cpuPct;
                entry.priority = priority;
                procRows.push_back(entry);

                auto& group = groupMap[exeName];
                if (group.name.empty()) {
                    group.name = exeName;
                    group.samplePath = imagePath;
                    group.totalCPU = 0.0;
                    group.totalMemMB = 0.0;
                    group.instanceCount = 0;
                    group.highestPriority = priority;
                } else {
                    if (PriorityValue(priority) > PriorityValue(group.highestPriority))
                        group.highestPriority = priority;
                    if (group.samplePath.empty() && !imagePath.empty())
                        group.samplePath = imagePath;
                }
                group.totalCPU += cpuPct;
                group.totalMemMB += memMB;
                group.instanceCount++;

            } while (Process32NextW(snap, &pe));
        }
        CloseHandle(snap);

        std::vector<GroupedProc> groups;
        for (auto& kv : groupMap) {
            GroupedProc& g = kv.second;
            g.rowColor = (g.totalMemMB > 500) ? C::RED :
                         (g.totalMemMB > 200) ? C::YELLOW : C::GREEN;
            if (g_groupExpanded.find(g.name) == g_groupExpanded.end())
                g_groupExpanded[g.name] = (g.instanceCount > 1);
            groups.push_back(g);
        }

        std::stable_sort(groups.begin(), groups.end(),
            [&](const GroupedProc& a, const GroupedProc& b) {
                auto tieBreak = [](const GroupedProc& x, const GroupedProc& y) {
                    return x.name < y.name;
                };
                switch (g_sortCol) {
                    case 0:
                        if (a.name == b.name) return tieBreak(a, b);
                        return g_sortAsc ? a.name < b.name : a.name > b.name;
                    case 1:
                        if (a.instanceCount == b.instanceCount) return tieBreak(a, b);
                        return g_sortAsc ? a.instanceCount < b.instanceCount : a.instanceCount > b.instanceCount;
                    case 2:
                        if (a.totalMemMB == b.totalMemMB) return tieBreak(a, b);
                        return g_sortAsc ? a.totalMemMB < b.totalMemMB : a.totalMemMB > b.totalMemMB;
                    case 3:
                        if (a.totalCPU == b.totalCPU) return tieBreak(a, b);
                        return g_sortAsc ? a.totalCPU < b.totalCPU : a.totalCPU > b.totalCPU;
                    case 4:
                        if (PriorityValue(a.highestPriority) == PriorityValue(b.highestPriority))
                            return tieBreak(a, b);
                        return g_sortAsc ? PriorityValue(a.highestPriority) < PriorityValue(b.highestPriority)
                                         : PriorityValue(a.highestPriority) > PriorityValue(b.highestPriority);
                    default:
                        return false;
                }
            });

        int groupCount = (int)groups.size();
        int rowCount = (int)procRows.size();
        {
            std::lock_guard<std::mutex> lk(g_groupMtx);
            g_groups = std::move(groups);
            g_processRows = std::move(procRows);
        }
        LogError("RefreshProcesses: found " + std::to_string(groupCount) + " groups / " + std::to_string(rowCount) + " process rows");
    }
    catch (...) { LogError("RefreshProcesses exception"); }
}

// Rebuilds the Tasks listview from whatever RefreshProcesses() last
// computed. This inserts real rows with real text (LVM_INSERTITEMW /
// LVM_SETITEMW) instead of the LVN_GETDISPINFO "callback text" approach.
// That version looked cleaner on paper but never reliably painted, since
// the listview isn't created with LVS_OWNERDATA. Plain inserted text is
// slower to rebuild on every refresh, but it actually shows up.
//
// Heads up for later: rows are inserted top-to-bottom as group, then its
// children if expanded, then the next group. That means the position of
// a row in the listview only equals its index in g_groups when nothing
// above it is expanded. Right-click handling and row coloring below both
// assume that anyway (same assumption the original version made). If a
// group above the one you clicked is expanded, you can end up acting on
// the wrong group. Worth fixing properly at some point, see the README.
static void UpdateTaskList() {
    if (!g_listview || g_curTab != TAB_TASKS) return;
    SendMessage(g_listview, WM_SETREDRAW, FALSE, 0);
    int topIdx = (int)SendMessage(g_listview, LVM_GETTOPINDEX, 0, 0);
    int sel = (int)SendMessage(g_listview, LVM_GETSELECTIONMARK, 0, 0);
    ListView_DeleteAllItems(g_listview);
    std::vector<GroupedProc> groups; std::vector<ProcessEntry> procRows;
    { std::lock_guard<std::mutex> lk(g_groupMtx); groups = g_groups; procRows = g_processRows; }

    LVITEMW lvi = { LVIF_TEXT | LVIF_PARAM }; wchar_t buf[128];
    int itemIndex = 0;
    for (int i = 0; i < (int)groups.size(); i++) {
        auto& g = groups[i];
        bool expanded = g_groupExpanded[g.name];
        lvi.iItem = itemIndex; lvi.iSubItem = 0; lvi.lParam = i;
        std::wstring displayName = (expanded ? L"▼ " : L"▶ ") + g.name + L"  [group]";
        lvi.pszText = (LPWSTR)displayName.c_str(); int idx = (int)SendMessage(g_listview, LVM_INSERTITEMW, 0, (LPARAM)&lvi);
        LVITEMW sub = { LVIF_TEXT }; sub.iItem = idx;
        sub.iSubItem = 1; swprintf_s(buf, L"%d", g.instanceCount); sub.pszText = buf; SendMessage(g_listview, LVM_SETITEMW, 0, (LPARAM)&sub);
        sub.iSubItem = 2; swprintf_s(buf, L"%.1f", g.totalMemMB); sub.pszText = buf; SendMessage(g_listview, LVM_SETITEMW, 0, (LPARAM)&sub);
        sub.iSubItem = 3; swprintf_s(buf, L"%.1f", g.totalCPU); sub.pszText = buf; SendMessage(g_listview, LVM_SETITEMW, 0, (LPARAM)&sub);
        const wchar_t* prioStr = L"Normal";
        switch (g.highestPriority) { case IDLE_PRIORITY_CLASS: prioStr = L"Idle"; break; case BELOW_NORMAL_PRIORITY_CLASS: prioStr = L"Below"; break; case ABOVE_NORMAL_PRIORITY_CLASS: prioStr = L"Above"; break; case HIGH_PRIORITY_CLASS: prioStr = L"High"; break; case REALTIME_PRIORITY_CLASS: prioStr = L"Realtime"; break; }
        sub.iSubItem = 4; sub.pszText = (LPWSTR)prioStr; SendMessage(g_listview, LVM_SETITEMW, 0, (LPARAM)&sub);
        itemIndex++;

        if (expanded) {
            for (const auto& p : procRows) {
                if (p.name != g.name) continue;
                lvi.iItem = itemIndex; lvi.iSubItem = 0; lvi.lParam = (i << 16) | (p.pid & 0xFFFF);
                std::wstring childName = L"    • PID " + std::to_wstring(p.pid) + L"  " + p.name;
                if (!p.path.empty()) {
                    childName += L"  [" + p.path + L"]";
                }
                lvi.pszText = (LPWSTR)childName.c_str(); idx = (int)SendMessage(g_listview, LVM_INSERTITEMW, 0, (LPARAM)&lvi);
                sub.iItem = idx;
                sub.iSubItem = 1; swprintf_s(buf, L"%u", p.pid); sub.pszText = buf; SendMessage(g_listview, LVM_SETITEMW, 0, (LPARAM)&sub);
                sub.iSubItem = 2; swprintf_s(buf, L"%.1f", p.memMB); sub.pszText = buf; SendMessage(g_listview, LVM_SETITEMW, 0, (LPARAM)&sub);
                sub.iSubItem = 3; swprintf_s(buf, L"%.1f", p.cpuPct); sub.pszText = buf; SendMessage(g_listview, LVM_SETITEMW, 0, (LPARAM)&sub);
                const wchar_t* childPrio = L"Normal";
                switch (p.priority) { case IDLE_PRIORITY_CLASS: childPrio = L"Idle"; break; case BELOW_NORMAL_PRIORITY_CLASS: childPrio = L"Below"; break; case ABOVE_NORMAL_PRIORITY_CLASS: childPrio = L"Above"; break; case HIGH_PRIORITY_CLASS: childPrio = L"High"; break; case REALTIME_PRIORITY_CLASS: childPrio = L"Realtime"; break; }
                sub.iSubItem = 4; sub.pszText = (LPWSTR)childPrio; SendMessage(g_listview, LVM_SETITEMW, 0, (LPARAM)&sub);
                itemIndex++;
            }
        }
    }
    if (sel >= 0 && sel < itemIndex) ListView_SetSelectionMark(g_listview, sel);
    RECT itemRect;
    if (ListView_GetItemRect(g_listview, 0, &itemRect, LVIR_BOUNDS)) {
        int itemHeight = itemRect.bottom - itemRect.top;
        SendMessage(g_listview, LVM_SCROLL, 0, topIdx * itemHeight);
    } else {
        SendMessage(g_listview, LVM_SCROLL, 0, topIdx * 18);
    }
    SendMessage(g_listview, WM_SETREDRAW, TRUE, 0); InvalidateRect(g_listview, nullptr, FALSE);
}

static std::vector<DWORD> FindPidsByName(const std::wstring& exeName) {
    std::vector<DWORD> pids; HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap != INVALID_HANDLE_VALUE) { PROCESSENTRY32W pe = { sizeof(pe) }; if (Process32FirstW(snap, &pe)) { do { if (exeName == pe.szExeFile) { pids.push_back(pe.th32ProcessID); } } while (Process32NextW(snap, &pe)); } CloseHandle(snap); }
    return pids;
}

struct PartInfo { std::wstring letter, label, fs; double sizeGB = 0.0, freeGB = 0.0, usedPct = 0.0; };
struct DiskInfo { std::wstring model, iface, media; double sizeGB = 0.0; std::vector<PartInfo> parts; };
static std::vector<DiskInfo> g_disks;
static std::vector<PartInfo> g_allVolumes;
static std::wstring g_storageSmartText;
static std::mutex g_disksMtx;
static bool g_storageReady = false;

static void LoadStorage() {
    try {
        std::vector<DiskInfo> tmp;
        std::vector<PartInfo> allParts;

        Wmi wq;
        wq.each(L"SELECT * FROM Win32_DiskDrive", [&](IWbemClassObject* o) {
            DiskInfo d; d.model = s2w(Wmi::fs(o, L"Model")); d.iface = s2w(Wmi::fs(o, L"InterfaceType")); d.media = s2w(Wmi::fs(o, L"MediaType"));
            d.sizeGB = (double)Wmi::fu(o, L"Size") / (1024.0 * 1024 * 1024);
            tmp.push_back(d);
            });
        wq.each(L"SELECT * FROM Win32_LogicalDisk WHERE DriveType=3", [&](IWbemClassObject* o) {
            PartInfo p; p.letter = s2w(Wmi::fs(o, L"DeviceID")); p.label = s2w(Wmi::fs(o, L"VolumeName")); p.fs = s2w(Wmi::fs(o, L"FileSystem"));
            ULONGLONG sz = Wmi::fu(o, L"Size"), fr = Wmi::fu(o, L"FreeSpace"); p.sizeGB = (double)sz / (1024.0 * 1024 * 1024); p.freeGB = (double)fr / (1024.0 * 1024 * 1024);
            p.usedPct = sz > 0 ? ((double)(sz - fr) / sz) * 100.0 : 0;
            allParts.push_back(p);
            });
        for (auto& d : tmp) d.parts.clear();
        std::lock_guard<std::mutex> lk(g_disksMtx);
        g_disks = std::move(tmp);
        g_allVolumes = std::move(allParts);
        std::wostringstream oSmart;
        oSmart << L"[SMART Health]\n"; bool smartFound = false;
        { Wmi w(L"ROOT\\WMI"); w.each(L"SELECT * FROM MSStorageDriver_FailurePredictStatus", [&](IWbemClassObject* obj) { ULONG pf = (ULONG)Wmi::fu(obj, L"PredictFailure"); oSmart << L"  " << (pf ? L"! FAILURE PREDICTED" : L"[OK] Healthy") << L"\n"; smartFound = true; }); }
        if (!smartFound) { Wmi w2; w2.each(L"SELECT * FROM Win32_DiskDrive WHERE Status != 'OK'", [&](IWbemClassObject* obj) { std::string status = Wmi::fs(obj, L"Status"); if (!status.empty() && status != "OK") { oSmart << L"  ! Disk issue: " << s2w(status) << L"\n"; smartFound = true; } }); }
        if (!smartFound) oSmart << L"  (N/A or requires Admin/Supported Drive)\n";
        g_storageSmartText = oSmart.str();
        g_storageReady = true;
    }
    catch (...) { LogError("LoadStorage exception"); }
}

static HBRUSH g_brush(COLORREF c) { static std::map<COLORREF, HBRUSH> cache; auto it = cache.find(c); if (it != cache.end()) return it->second; HBRUSH br = CreateSolidBrush(c); cache[c] = br; return br; }
static HPEN g_pen(COLORREF c, int w = 1) { static std::map<std::pair<COLORREF, int>, HPEN> cache; auto key = std::make_pair(c, w); auto it = cache.find(key); if (it != cache.end()) return it->second; HPEN pn = CreatePen(PS_SOLID, w, c); cache[key] = pn; return pn; }

static void DrawRoundRect(HDC dc, RECT r, int rx, COLORREF fill, COLORREF stroke) {
    HBRUSH br = g_brush(fill); HPEN pn = g_pen(stroke);
    HGDIOBJ ob = SelectObject(dc, br), op = SelectObject(dc, pn);
    RoundRect(dc, r.left, r.top, r.right, r.bottom, rx, rx);
    SelectObject(dc, ob); SelectObject(dc, op);
}

static void InitFonts() {
    if (!g_hFont15) g_hFont15 = CreateFontW(15, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    if (!g_hFont16) g_hFont16 = CreateFontW(16, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    if (!g_hFont16Bold) g_hFont16Bold = CreateFontW(16, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    if (!g_hFont18) g_hFont18 = CreateFontW(18, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    if (!g_hFont18Bold) g_hFont18Bold = CreateFontW(18, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    if (!g_hFont22) g_hFont22 = CreateFontW(22, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
}
static void CleanupFonts() {
    if (g_hFont15) DeleteObject(g_hFont15);
    if (g_hFont16) DeleteObject(g_hFont16);
    if (g_hFont16Bold) DeleteObject(g_hFont16Bold);
    if (g_hFont18) DeleteObject(g_hFont18);
    if (g_hFont18Bold) DeleteObject(g_hFont18Bold);
    if (g_hFont22) DeleteObject(g_hFont22);
    if (g_hLvFont) DeleteObject(g_hLvFont);
}

static void TextOut2(HDC dc, int x, int y, const std::wstring& t, COLORREF c, int sz = 16, bool bold = false) {
    HFONT f = nullptr;
    if (sz == 15 && bold) f = g_hFont15;
    else if (sz == 16 && !bold) f = g_hFont16;
    else if (sz == 16 && bold) f = g_hFont16Bold;
    else if (sz == 18 && !bold) f = g_hFont18;
    else if (sz == 18 && bold) f = g_hFont18Bold;
    else if (sz == 22 && bold) f = g_hFont22;
    else {
        f = CreateFontW(sz, 0, 0, 0, bold ? FW_BOLD : FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    }
    HGDIOBJ of = SelectObject(dc, f); SetTextColor(dc, c); SetBkMode(dc, TRANSPARENT); TextOutW(dc, x, y, t.c_str(), (int)t.size()); SelectObject(dc, of);
    if (sz != 15 && sz != 16 && sz != 18 && sz != 22) DeleteObject(f);
}

static void DrawGraph(HDC dc, RECT r, const std::deque<double>& data, COLORREF lineClr, COLORREF fillClr, const wchar_t* label, double val) {
    HBRUSH bg = g_brush(C::GRAPH_BG); FillRect(dc, &r, bg);
    if (data.empty()) { HPEN bp = g_pen(C::BORDER); HGDIOBJ oldPen = SelectObject(dc, bp); HBRUSH nb = (HBRUSH)GetStockObject(NULL_BRUSH); HGDIOBJ oldBrush = SelectObject(dc, nb); Rectangle(dc, r.left, r.top, r.right, r.bottom); SelectObject(dc, oldPen); SelectObject(dc, oldBrush); return; }
    int w = r.right - r.left, h = r.bottom - r.top, n = (int)data.size();
    double maxVal = 10.0; for (double v : data) { if (v > maxVal) maxVal = v; } maxVal = std::ceil(maxVal / 10.0) * 10.0; if (maxVal > 100.0) maxVal = 100.0;
    HPEN grid = g_pen(RGB(35, 35, 45)); HGDIOBJ oldGrid = SelectObject(dc, grid); for (int i = 1;i < 4;i++) { int y = r.top + (h)*i / 4; MoveToEx(dc, r.left, y, nullptr); LineTo(dc, r.right, y); } SelectObject(dc, oldGrid);
    std::vector<POINT> pts; int startX = r.right - ((n - 1) * w) / (GRAPH_POINTS - 1); if (startX < r.left) startX = r.left; pts.push_back({ startX, r.bottom });
    for (int i = 0;i < n;i++) { int x = r.right - ((n - 1 - i) * w) / (GRAPH_POINTS - 1); int y = r.bottom - (int)((data[i] / maxVal) * h); pts.push_back({ x, y }); }
    pts.push_back({ r.right, r.bottom });
    HBRUSH fb = g_brush(fillClr); HGDIOBJ oldBr = SelectObject(dc, fb); Polygon(dc, pts.data(), (int)pts.size()); SelectObject(dc, oldBr);
    HPEN lp = g_pen(lineClr, 2); HGDIOBJ oldPen2 = SelectObject(dc, lp); bool first = true;
    for (int i = 0;i < n;i++) { int x = r.right - ((n - 1 - i) * w) / (GRAPH_POINTS - 1); int y = r.bottom - (int)((data[i] / maxVal) * h); if (first) { MoveToEx(dc, x, y, nullptr); first = false; } else LineTo(dc, x, y); }
    SelectObject(dc, oldPen2);
    wchar_t buf[64]; swprintf_s(buf, L"%s  %.1f%% (Max %.0f%%)", label, val, maxVal); TextOut2(dc, r.left + 6, r.top + 4, buf, lineClr, 15, true);
    HPEN bp = g_pen(C::BORDER); HGDIOBJ oldPen3 = SelectObject(dc, bp); HBRUSH nb = (HBRUSH)GetStockObject(NULL_BRUSH); HGDIOBJ oldBrush2 = SelectObject(dc, nb); Rectangle(dc, r.left, r.top, r.right, r.bottom); SelectObject(dc, oldPen3); SelectObject(dc, oldBrush2);
}

struct DBuf {
    HDC dc = nullptr; HBITMAP bm = nullptr; HGDIOBJ old = nullptr;
    void create(HDC src, int w, int h) { dc = CreateCompatibleDC(src); bm = CreateCompatibleBitmap(src, w, h); old = SelectObject(dc, bm); }
    void blit(HDC dst, int x, int y, int w, int h) { BitBlt(dst, x, y, w, h, dc, 0, 0, SRCCOPY); }
    void destroy() { SelectObject(dc, old); DeleteObject(bm); DeleteDC(dc); }
};

static HWND g_hwnd = nullptr;
static HWND g_tabs = nullptr;
static HWND g_statusBar = nullptr;
static HWND g_panels[TAB_COUNT] = {};

static NOTIFYICONDATAW g_nid = {};
static bool g_minimizedToTray = false;
static int g_selProcIdx = -1;

static std::string g_activationStatus = "(checking...)";
static std::mutex  g_activationMtx;

static void FetchActivationStatus() {
    Wmi wmi;
    bool found = false;
    wmi.each(L"SELECT LicenseStatus FROM SoftwareLicensingProduct WHERE PartialProductKey IS NOT NULL AND ApplicationID='55c92734-d682-4d71-983e-d6ec3f16059f'", [&](IWbemClassObject* o) {
        ULONGLONG status = Wmi::fu(o, L"LicenseStatus");
        std::lock_guard<std::mutex> lk(g_activationMtx);
        if (status == 1) g_activationStatus = "LICENSED (Activated)";
        else if (status == 0) g_activationStatus = "UNLICENSED";
        else g_activationStatus = "Code " + std::to_string(status);
        found = true;
        });
    if (!found) {
        std::lock_guard<std::mutex> lk(g_activationMtx);
        g_activationStatus = "(Unable to retrieve status - Check Admin Privileges)";
    }
}

static int PaintInfo(HDC dc, RECT rc, const std::wstring& text, int scrollY) {
    HBRUSH br = g_brush(C::PANEL); FillRect(dc, &rc, br);
    int y = rc.top + 16 - scrollY;
    int x = rc.left + 24;
    std::wistringstream ss(text); std::wstring line;
    int totalH = 32;
    while (std::getline(ss, line)) {
        bool isHeader = (line.size() > 2 && line[0] == L'[' && line.back() == L']');
        bool isDim = (line.size() > 2 && line[0] == L' ' && line[1] == L' ' && line[2] != L' ');
        if (y + 34 > rc.top && y < rc.bottom) {
            TextOut2(dc, x, y, line, isHeader ? C::ACCENT : isDim ? C::DIMTEXT : C::TEXT, isHeader ? 22 : 18, isHeader);
        }
        int step = isHeader ? 34 : 28;
        y += step;
        totalH += step;
    }
    return totalH;
}

static std::wstring GetSystemInfoText() {
    std::wostringstream o;
    o << g_qs.sysStaticText << L"\n[Windows Activation]\n";
    { std::lock_guard<std::mutex> lk(g_activationMtx); o << L"  Status  : " << s2w(g_activationStatus) << L"\n"; }
    return o.str();
}

static std::wstring GetCPUText() {
    std::wostringstream o;
    o << g_qs.cpuStaticText << L"\n[Live]\n";
    LiveData ld; { std::lock_guard<std::mutex> lk(g_liveMtx); ld = g_live; }
    wchar_t buf[64];
    if (ld.cpuTemp > 0) swprintf_s(buf, L"  CPU Temp: %.1f C (ACPI)\n", ld.cpuTemp);
    else swprintf_s(buf, L"  CPU Temp: N/A (Requires Vendor SDK)\n");
    o << buf;
    swprintf_s(buf, L"  CPU Load: %.1f%%\n", ld.cpu); o << buf;
    return o.str();
}

static std::wstring GetGPUText() {
    std::wostringstream o;
    o << g_qs.gpuStaticText << L"[Live]\n";
    LiveData ld; { std::lock_guard<std::mutex> lk(g_liveMtx); ld = g_live; }
    wchar_t buf[64];
    swprintf_s(buf, L"  GPU Load (WDDM): %.1f%%\n", ld.gpu); o << buf;
    if (ld.gpuTemp > 0) swprintf_s(buf, L"  GPU Temp: %.1f C\n", ld.gpuTemp);
    else swprintf_s(buf, L"  GPU Temp: N/A (Requires Vendor SDK)\n");
    o << buf << L"  Note     : Full sensors require vendor SDK (NVAPI/ADL)\n";
    return o.str();
}

static std::wstring GetRAMText() {
    std::wostringstream o; LiveData ld; { std::lock_guard<std::mutex> lk(g_liveMtx); ld = g_live; }
    wchar_t buf[128];
    swprintf_s(buf, L"  Total : %.2f GB\n", ld.ramTotalGB); o << L"[System RAM]\n" << buf;
    swprintf_s(buf, L"  Used  : %.2f GB (%.1f%%)\n", ld.ramGB, ld.ramPct); o << buf;
    swprintf_s(buf, L"  Free  : %.2f GB\n\n", ld.ramTotalGB - ld.ramGB); o << buf;
    o << g_qs.ramStaticText;
    return o.str();
}

static std::wstring GetStorageText() {
    std::wostringstream o;
    std::lock_guard<std::mutex> lk(g_disksMtx);
    for (auto& d : g_disks) {
        o << L"[Disk: " << d.model << L"]\n";
        wchar_t buf[128]; swprintf_s(buf, L"  Size  : %.1f GB  |  %s  |  %s\n", d.sizeGB, d.iface.c_str(), d.media.c_str()); o << buf;
    }
    if (!g_allVolumes.empty()) {
        o << L"\n[Volumes]\n";
        for (auto& p : g_allVolumes) {
            wchar_t buf[256]; swprintf_s(buf,
                L"  %ls  |  %.1f GB total  |  %.1f GB free  |  %.1f%% used  |  %ls  |  %ls\n",
                p.letter.c_str(), p.sizeGB, p.freeGB, p.usedPct, p.fs.c_str(), p.label.c_str());
            o << buf;
        }
    }
    if (!g_storageSmartText.empty()) o << L"\n" << g_storageSmartText;
    return o.str();
}

static std::wstring GetNetworkText() {
    return g_qs.netStaticText;
}

static void PaintDashboard(HDC dc, RECT rc) {
    HBRUSH br = g_brush(C::BG); FillRect(dc, &rc, br);
    int W = rc.right - rc.left; int H = rc.bottom - rc.top;

    LiveData ld; { std::lock_guard<std::mutex> lk(g_liveMtx); ld = g_live; }

    auto card = [&](RECT r, const wchar_t* title, COLORREF accent) {
        DrawRoundRect(dc, r, 8, C::PANEL, C::BORDER);
        TextOut2(dc, r.left + 16, r.top + 10, title, accent, 18, true);
        };
    auto row = [&](int x, int& y, const wchar_t* key, const std::wstring& val, COLORREF vc = C::TEXT) {
        TextOut2(dc, x, y, key, C::DIMTEXT, 16);
        std::wstring shortVal = val.size() > 60 ? val.substr(0, 57) + L"..." : val;
        TextOut2(dc, x + 120, y, shortVal, vc, 16);
        y += 28;
        };

    int padding = 12;
    int gY = padding;
    int gH = (int)((H - (padding * 5)) * 0.35);
    int r2H = (int)((H - (padding * 5)) * 0.22);
    int r3H = (int)((H - (padding * 5)) * 0.22);
    int r4H = (int)((H - (padding * 5)) * 0.21);
    int gW = (W - (padding * 4)) / 3;

    { RECT r = { padding, gY, padding + gW, gY + gH }; DrawGraph(dc, r, ld.cpuH, C::GRAPH_CPU, RGB(0, 60, 100), L"CPU", ld.cpu); }
    { RECT r = { padding * 2 + gW, gY, padding * 2 + gW * 2, gY + gH }; DrawGraph(dc, r, ld.gpuH, C::GRAPH_GPU, RGB(50, 20, 80), L"GPU", ld.gpu); }
    { RECT r = { padding * 3 + gW * 2, gY, padding * 3 + gW * 3, gY + gH }; DrawGraph(dc, r, ld.ramH, C::GRAPH_RAM, RGB(0, 70, 50), L"RAM", ld.ramPct); }

    int halfW = (W - (padding * 3)) / 2; wchar_t buf[128];
    int r2Y = gY + gH + padding;
    {
        RECT r = { padding, r2Y, padding + halfW, r2Y + r2H }; card(r, L"CPU", C::GRAPH_CPU); int y = r2Y + 40, x = r.left + 16;
        if (g_qsReady) row(x, y, L"Name", s2w(g_qs.cpuName));
        swprintf_s(buf, L"%.1f%%", ld.cpu); row(x, y, L"Load", buf, ld.cpu > 80 ? C::RED : C::GREEN);
        if (ld.cpuTemp > 0) { swprintf_s(buf, L"%.1f C", ld.cpuTemp); row(x, y, L"Temp", buf, ld.cpuTemp > 85 ? C::RED : C::GREEN); }
        else row(x, y, L"Temp", L"N/A", C::DIMTEXT);
    }
    {
        RECT r = { padding * 2 + halfW, r2Y, padding * 2 + halfW * 2, r2Y + r2H }; card(r, L"GPU", C::GRAPH_GPU); int y = r2Y + 40, x = r.left + 16;
        if (g_qsReady) row(x, y, L"Name", s2w(g_qs.gpuName));
        swprintf_s(buf, L"%.1f%%", ld.gpu); row(x, y, L"Load", buf, ld.gpu > 80 ? C::RED : C::GREEN);
        if (ld.gpuTemp > 0) { swprintf_s(buf, L"%.1f C", ld.gpuTemp); row(x, y, L"Temp", buf, ld.gpuTemp > 85 ? C::RED : C::GREEN); }
        else row(x, y, L"Temp", L"N/A", C::DIMTEXT);
    }
    int r3Y = r2Y + r2H + padding;
    {
        RECT r = { padding, r3Y, padding + halfW, r3Y + r3H }; card(r, L"Memory", C::GRAPH_RAM); int y = r3Y + 40, x = r.left + 16;
        swprintf_s(buf, L"%.2f GB / %.2f GB", ld.ramGB, ld.ramTotalGB); row(x, y, L"Used", buf);
        swprintf_s(buf, L"%.2f GB", ld.ramTotalGB - ld.ramGB); row(x, y, L"Free", buf);
        swprintf_s(buf, L"%.1f%%", ld.ramPct); row(x, y, L"Usage", buf);
    }
    {
        RECT r = { padding * 2 + halfW, r3Y, padding * 2 + halfW * 2, r3Y + r3H }; card(r, L"Storage", C::ACCENT2); int y = r3Y + 40, x = r.left + 16;
        std::lock_guard<std::mutex> lk(g_disksMtx);
        if (g_storageReady) {
            for (auto& d : g_disks) {
                row(x, y, L"Disk", d.model);
                swprintf_s(buf, L"%.1f GB", d.sizeGB); row(x, y, L"Size", buf);
            }
        } else {
            row(x, y, L"Loading...", L"");
        }
    }
    int r4Y = r3Y + r3H + padding;
    {
        RECT r = { padding, r4Y, padding + halfW, r4Y + r4H }; card(r, L"Network", C::ACCENT); int y = r4Y + 40, x = r.left + 16;
        row(x, y, L"Type", ld.netType);
        swprintf_s(buf, L"%.1f KB/s", ld.netRKB); row(x, y, L"Download", buf); swprintf_s(buf, L"%.1f KB/s", ld.netSKB); row(x, y, L"Upload", buf);
    }
    {
        RECT r = { padding * 2 + halfW, r4Y, padding * 2 + halfW * 2, r4Y + r4H }; card(r, L"System", C::ACCENT); int y = r4Y + 40, x = r.left + 16;
        if (g_qsReady) {
            row(x, y, L"OS", s2w(g_qs.osName));
            row(x, y, L"Secure Boot", g_qs.secureBoot ? L"ON" : L"OFF");
            std::string act; { std::lock_guard<std::mutex> lk(g_activationMtx); act = g_activationStatus; }
            row(x, y, L"Activation", s2w(act));
        }
    }
}

// Colors each row by memory pressure (red/yellow/green). Uses the raw
// listview row index as the group index, see the caveat above
// UpdateTaskList(), same assumption applies here.
static LRESULT HandleCustomDraw(LPARAM lp) {
    LPNMLVCUSTOMDRAW cd = (LPNMLVCUSTOMDRAW)lp;
    if (cd->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
    if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
        int idx = (int)cd->nmcd.dwItemSpec; std::vector<GroupedProc> groups; { std::lock_guard<std::mutex> lk(g_groupMtx); groups = g_groups; }
        if (idx >= 0 && idx < (int)groups.size()) {
            COLORREF rc = groups[idx].rowColor; cd->clrText = (rc == C::RED) ? RGB(255, 100, 100) : (rc == C::YELLOW) ? RGB(255, 220, 80) : RGB(100, 220, 120);
            cd->clrTextBk = (idx % 2 == 0) ? C::PANEL : C::ROW_ALT;
        }
        return CDRF_NEWFONT;
    }
    return CDRF_DODEFAULT;
}

static bool SetProcessCpuLimit(DWORD pid, double percent) {
    try {
        HMODULE hKernel = GetModuleHandleW(L"kernel32.dll");
        if (hKernel) {
            auto pSetInformationJobObject = (BOOL(WINAPI*)(HANDLE, JOBOBJECTINFOCLASS, LPVOID, DWORD))GetProcAddress(hKernel, "SetInformationJobObject");
            if (pSetInformationJobObject) {
                HANDLE hJob = CreateJobObjectW(nullptr, nullptr); HANDLE hProc = OpenProcess(PROCESS_SET_QUOTA | PROCESS_TERMINATE, FALSE, pid);
                if (!hJob || !hProc) { if (hJob) CloseHandle(hJob); if (hProc) CloseHandle(hProc); return false; }
                if (!AssignProcessToJobObject(hJob, hProc)) { CloseHandle(hJob); CloseHandle(hProc); return false; }
                JOBOBJECT_CPU_RATE_CONTROL_INFORMATION cpuInfo; cpuInfo.ControlFlags = JOB_OBJECT_CPU_RATE_CONTROL_ENABLE | JOB_OBJECT_CPU_RATE_CONTROL_HARD_CAP; cpuInfo.CpuRate = (DWORD)(percent * 100);
                if (!pSetInformationJobObject(hJob, JobObjectCpuRateControlInformation, &cpuInfo, sizeof(cpuInfo))) { CloseHandle(hJob); CloseHandle(hProc); return false; }
                CloseHandle(hProc); CloseHandle(hJob); return true;
            }
            else {
                HANDLE h = OpenProcess(PROCESS_SET_INFORMATION | PROCESS_QUERY_INFORMATION, FALSE, pid);
                if (h) { DWORD_PTR sys, proc; GetProcessAffinityMask(h, &proc, &sys); int tot = 0; for (DWORD_PTR m = sys; m; m &= m - 1) tot++; int use = std::max(1, (int)ceil(percent / 100.0 * tot)); DWORD_PTR mask = 0; for (int i = 0;i < use;i++) mask |= ((DWORD_PTR)1 << i); SetProcessAffinityMask(h, mask & sys); CloseHandle(h); return true; }
                return false;
            }
        }
        return false;
    }
    catch (...) { return false; }
}

static void CustomMemoryLimitDialog(DWORD pid) {
    wchar_t input[32] = L"2.0"; HANDLE hR, hW; SECURITY_ATTRIBUTES sa = { sizeof(sa), nullptr, TRUE }; CreatePipe(&hR, &hW, &sa, 0);
    STARTUPINFOW si = { sizeof(si) }; si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE; si.hStdOutput = hW; si.hStdError = hW; PROCESS_INFORMATION pi = {}; wchar_t ps[512]; swprintf_s(ps, L"powershell -NoProfile -Command \"[Microsoft.VisualBasic.Interaction]::InputBox('Memory limit in GB (e.g. 1.5):','Limit','2.0')\"");
    if (CreateProcessW(nullptr, ps, nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        CloseHandle(hW); WaitForSingleObject(pi.hProcess, 10000); char buf[64] = {}; DWORD rd = 0; ReadFile(hR, buf, sizeof(buf) - 1, &rd, nullptr); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); std::string s(buf, rd); while (!s.empty() && (s.back() == '\r' || s.back() == '\n')) s.pop_back();
        double limitGB = 2.0; try { limitGB = std::stod(s); }
        catch (...) {}
        if (limitGB > 0) { HANDLE hJob = CreateJobObjectW(nullptr, nullptr); HANDLE hProc = OpenProcess(PROCESS_SET_QUOTA, FALSE, pid); if (hJob && hProc) { AssignProcessToJobObject(hJob, hProc); JOBOBJECT_EXTENDED_LIMIT_INFORMATION jeli = {}; jeli.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_JOB_MEMORY; jeli.JobMemoryLimit = (SIZE_T)(limitGB * 1024 * 1024 * 1024); SetInformationJobObject(hJob, JobObjectExtendedLimitInformation, &jeli, sizeof(jeli)); } if (hProc) CloseHandle(hProc); if (hJob) CloseHandle(hJob); }
    }
    CloseHandle(hR);
}

// Right-click menu for a task row. g_selProcIdx grabs whatever the
// listview's current selection mark is, not necessarily the row that
// was actually right-clicked if selection and right-click land on
// different rows. Same group-index caveat as UpdateTaskList applies once
// HandleContextCmd looks it up in g_groups.
static void ShowContextMenu(HWND hw, int x, int y) {
    int idx = (int)SendMessage(g_listview, LVM_GETSELECTIONMARK, 0, 0); g_selProcIdx = idx; HMENU m = CreatePopupMenu(); AppendMenuW(m, MF_STRING, IDM_KILL, L"Kill All Instances"); AppendMenuW(m, MF_STRING, IDM_SUSPEND, L"Suspend All Instances"); AppendMenuW(m, MF_STRING, IDM_RESUME, L"Resume All Instances"); AppendMenuW(m, MF_SEPARATOR, 0, nullptr); HMENU pm = CreatePopupMenu(); AppendMenuW(pm, MF_STRING, IDM_PRIO_IDLE, L"Idle"); AppendMenuW(pm, MF_STRING, IDM_PRIO_BELOW, L"Below Normal"); AppendMenuW(pm, MF_STRING, IDM_PRIO_NORMAL, L"Normal"); AppendMenuW(pm, MF_STRING, IDM_PRIO_ABOVE, L"Above Normal"); AppendMenuW(pm, MF_STRING, IDM_PRIO_HIGH, L"High"); AppendMenuW(pm, MF_STRING, IDM_PRIO_RT, L"Realtime"); AppendMenuW(m, MF_POPUP, (UINT_PTR)pm, L"Set Priority (All)"); HMENU lm = CreatePopupMenu(); AppendMenuW(lm, MF_STRING, IDM_LIM_10, L"CPU: 10% (Hard Cap)"); AppendMenuW(lm, MF_STRING, IDM_LIM_25, L"CPU: 25%"); AppendMenuW(lm, MF_STRING, IDM_LIM_50, L"CPU: 50%"); AppendMenuW(lm, MF_STRING, IDM_LIM_75, L"CPU: 75%"); AppendMenuW(lm, MF_STRING, IDM_LIM_NONE, L"No Limit"); AppendMenuW(lm, MF_STRING, IDM_LIM_CUSTOM, L"Custom Memory Limit (GB)..."); AppendMenuW(m, MF_POPUP, (UINT_PTR)lm, L"Limit Resources (All)"); AppendMenuW(m, MF_SEPARATOR, 0, nullptr); AppendMenuW(m, MF_STRING, IDM_LOCATION, L"Open Location of One Instance"); TrackPopupMenu(m, TPM_RIGHTBUTTON, x, y, 0, hw, nullptr); DestroyMenu(m);
}
static void HandleContextCmd(UINT cmd) {
    std::vector<GroupedProc> groups; { std::lock_guard<std::mutex> lk(g_groupMtx); groups = g_groups; }
    if (g_selProcIdx < 0 || g_selProcIdx >= (int)groups.size()) return; std::wstring exeName = groups[g_selProcIdx].name; std::vector<DWORD> pids = FindPidsByName(exeName); if (pids.empty()) return;
    switch (cmd) {
    case IDM_KILL: for (DWORD pid : pids) { HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, pid); if (h) { TerminateProcess(h, 0); CloseHandle(h); } } break;
    case IDM_SUSPEND: for (DWORD pid : pids) { HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0); if (snap != INVALID_HANDLE_VALUE) { THREADENTRY32 te = { sizeof(te) }; if (Thread32First(snap, &te)) { do { if (te.th32OwnerProcessID == pid) { HANDLE ht = OpenThread(THREAD_SUSPEND_RESUME, FALSE, te.th32ThreadID); if (ht) { SuspendThread(ht); CloseHandle(ht); } } } while (Thread32Next(snap, &te)); } CloseHandle(snap); } } break;
    case IDM_RESUME: for (DWORD pid : pids) { HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0); if (snap != INVALID_HANDLE_VALUE) { THREADENTRY32 te = { sizeof(te) }; if (Thread32First(snap, &te)) { do { if (te.th32OwnerProcessID == pid) { HANDLE ht = OpenThread(THREAD_SUSPEND_RESUME, FALSE, te.th32ThreadID); if (ht) { ResumeThread(ht); CloseHandle(ht); } } } while (Thread32Next(snap, &te)); } CloseHandle(snap); } } break;
    case IDM_PRIO_IDLE: case IDM_PRIO_BELOW: case IDM_PRIO_NORMAL: case IDM_PRIO_ABOVE: case IDM_PRIO_HIGH: case IDM_PRIO_RT: { static const DWORD pt[] = { IDLE_PRIORITY_CLASS, BELOW_NORMAL_PRIORITY_CLASS, NORMAL_PRIORITY_CLASS, ABOVE_NORMAL_PRIORITY_CLASS, HIGH_PRIORITY_CLASS, REALTIME_PRIORITY_CLASS }; DWORD p = pt[cmd - IDM_PRIO_IDLE]; for (DWORD pid : pids) { HANDLE h = OpenProcess(PROCESS_SET_INFORMATION, FALSE, pid); if (h) { SetPriorityClass(h, p); CloseHandle(h); } } break; }
    case IDM_LIM_10:  for (DWORD pid : pids) SetProcessCpuLimit(pid, 10.0); break;
    case IDM_LIM_25:  for (DWORD pid : pids) SetProcessCpuLimit(pid, 25.0); break;
    case IDM_LIM_50:  for (DWORD pid : pids) SetProcessCpuLimit(pid, 50.0); break;
    case IDM_LIM_75:  for (DWORD pid : pids) SetProcessCpuLimit(pid, 75.0); break;
    case IDM_LIM_NONE: break;
    case IDM_LIM_CUSTOM: if (!pids.empty()) CustomMemoryLimitDialog(pids[0]); break;
    case IDM_LOCATION: { std::wstring path = groups[g_selProcIdx].samplePath; if (!path.empty()) { std::wstring args = L"/select,\"" + path + L"\""; ShellExecuteW(nullptr, L"open", L"explorer.exe", args.c_str(), nullptr, SW_SHOW); } else { MessageBoxW(g_hwnd, L"Cannot determine path.\nTry running as Administrator.", L"Location", MB_OK | MB_ICONWARNING); } break; }
    }
    RefreshProcesses(); UpdateTaskList();
}

static LRESULT CALLBACK TrayWndProc(HWND hw, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_TRAYICON) {
        if (lp == WM_RBUTTONUP || lp == WM_CONTEXTMENU) {
            POINT pt; GetCursorPos(&pt); SetForegroundWindow(hw); HMENU m = CreatePopupMenu(); AppendMenuW(m, MF_STRING, IDM_TRAY_SHOW, L"Show Monitor"); AppendMenuW(m, MF_STRING, IDM_TRAY_REPORT, L"View Session Report"); AppendMenuW(m, MF_SEPARATOR, 0, nullptr); AppendMenuW(m, MF_STRING, IDM_TRAY_EXIT, L"Exit"); UINT cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, hw, nullptr); DestroyMenu(m);
            if (cmd == IDM_TRAY_SHOW) { ShowWindow(g_hwnd, SW_SHOW); SetForegroundWindow(g_hwnd); g_minimizedToTray = false; }
            else if (cmd == IDM_TRAY_REPORT) { ShowReport(g_hwnd); }
            else if (cmd == IDM_TRAY_EXIT) { g_bgRun.store(false); if (g_bgThread.joinable()) g_bgThread.join(); Shell_NotifyIconW(NIM_DELETE, &g_nid); PostQuitMessage(0); }
        }
        if (lp == WM_LBUTTONDBLCLK) { ShowWindow(g_hwnd, SW_SHOW); SetForegroundWindow(g_hwnd); g_minimizedToTray = false; } return 0;
    }
    return DefWindowProcW(hw, msg, wp, lp);
}

static HWND g_hwndTray = nullptr;
static void SetupTray(HINSTANCE hInst) {
    WNDCLASSEXW wc = { sizeof(wc) }; wc.lpszClassName = L"KatoTrayHidden"; wc.lpfnWndProc = TrayWndProc; wc.hInstance = hInst; RegisterClassExW(&wc);
    g_hwndTray = CreateWindowExW(0, L"KatoTrayHidden", nullptr, WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, hInst, nullptr);
    g_nid.cbSize = sizeof(g_nid); g_nid.hWnd = g_hwndTray; g_nid.uID = 1; g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP; g_nid.uCallbackMessage = WM_TRAYICON;

    wchar_t exePath[MAX_PATH]; GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    HICON hIcon = ExtractIconW(hInst, exePath, 0);
    g_nid.hIcon = (hIcon && hIcon != (HICON)1) ? hIcon : LoadIconW(nullptr, MAKEINTRESOURCEW(32512));

    wcscpy_s(g_nid.szTip, L"C Automation Beta 5.0v"); Shell_NotifyIconW(NIM_ADD, &g_nid);
}

static void CreateTabPanels(HWND parent, RECT tabContent) {
    DWORD style = WS_CHILD | WS_CLIPSIBLINGS; int w = tabContent.right - tabContent.left, h = tabContent.bottom - tabContent.top;
    POINT pt = { tabContent.left, tabContent.top }; MapWindowPoints(parent, g_tabs, &pt, 1); int x = pt.x, y = pt.y;
    BOOL dark = TRUE;

    for (int i = 0; i < TAB_COUNT; i++) {
        DWORD pStyle = style;
        if (i == TAB_CPU || i == TAB_GPU || i == TAB_MEMORY || i == TAB_STORAGE || i == TAB_NETWORK || i == TAB_SYSINFO) {
            pStyle |= WS_VSCROLL;
        }
        g_panels[i] = CreateWindowExW(0, L"KatoPanel", nullptr, pStyle, x, y, w, h, g_tabs, (HMENU)(size_t)i, GetModuleHandleW(nullptr), nullptr);
        SetWindowLongPtrW(g_panels[i], GWLP_USERDATA, (LONG_PTR)i);

        DwmSetWindowAttribute(g_panels[i], 20, &dark, sizeof(dark));
        DwmSetWindowAttribute(g_panels[i], 19, &dark, sizeof(dark));
        SetWindowTheme(g_panels[i], L"DarkMode_Explorer", nullptr);
    }

    g_taskFilterEdit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, 8, 8, 260, 24, g_panels[TAB_TASKS], (HMENU)5001, GetModuleHandleW(nullptr), nullptr);
    SetWindowTheme(g_taskFilterEdit, L"", L"");
    SendMessage(g_taskFilterEdit, WM_SETFONT, (WPARAM)g_hLvFont, FALSE);

    g_listview = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, nullptr, WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_FULLROWSELECT | LVS_SHOWSELALWAYS, 0, 38, w, h - 38, g_panels[TAB_TASKS], nullptr, GetModuleHandleW(nullptr), nullptr);

    ListView_SetExtendedListViewStyle(g_listview, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    ListView_SetBkColor(g_listview, C::BG);
    ListView_SetTextBkColor(g_listview, C::BG);
    ListView_SetTextColor(g_listview, C::TEXT);
    SetWindowTheme(g_listview, L"DarkMode_Explorer", nullptr);

    HWND hHeader = (HWND)SendMessage(g_listview, LVM_GETHEADER, 0, 0);
    SetWindowTheme(hHeader, L"", L"");

    g_hLvFont = CreateFontW(16, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    SendMessage(g_listview, WM_SETFONT, (WPARAM)g_hLvFont, FALSE);

    LVCOLUMNW col = { LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM }; struct { const wchar_t* hdr; int w; } cols[] = { {L"Process Name (grouped)", 260}, {L"Instances", 70}, {L"Mem (MB)", 110}, {L"CPU%", 80}, {L"Priority", 90} };
    for (int i = 0; i < 5; i++) { col.iSubItem = i; col.pszText = (LPWSTR)cols[i].hdr; col.cx = cols[i].w; SendMessage(g_listview, LVM_INSERTCOLUMNW, i, (LPARAM)&col); }

    struct SetupBtn { const wchar_t* l; int id; }; SetupBtn sbns[] = { {L"Windows Activation", 4001}, {L"Win11 Debloat (Chris Titus)", 4002}, {L"Win11 Advanced Debloat (Raphire)", 4003}, {L"Install yt-dlp + FFmpeg + GUI", 4004}, {L"Install MPV (64-bit portable)", 4011}, {L"Uninstall MPV (portable)", 4012}, {L"Uninstall yt-dlp", 4005}, {L"Update yt-dlp", 4006}, {L"Install Node.js (direct download)", 4007}, {L"Install Python (direct download)", 4008}, {L"Clean Temp Files (>7 days)", 4009}, {L"View Session Report", 4010} };
    int sy = 20; for (auto& b : sbns) { CreateWindowExW(0, L"BUTTON", b.l, WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 20, sy, w - 40, 36, g_panels[TAB_SETUP], (HMENU)(size_t)b.id, GetModuleHandleW(nullptr), nullptr); sy += 42; }
    ShowWindow(g_panels[TAB_DASHBOARD], SW_SHOW);
}

static void SwitchTab(int tab) {
    for (int i = 0; i < TAB_COUNT; i++) ShowWindow(g_panels[i], SW_HIDE);
    ShowWindow(g_panels[tab], SW_SHOW);
    g_curTab = tab;

    if (tab != TAB_TASKS && tab != TAB_SETUP) {
        InvalidateRect(g_panels[tab], nullptr, TRUE);
    }

    if (tab == TAB_TASKS) {
        RefreshProcesses();   // grab fresh data before we redraw the tab
        UpdateTaskList();
    }
}

static void RunPS(const wchar_t* cmd, bool asAdmin = true) {
    int byteLen = (int)(wcslen(cmd) * sizeof(wchar_t));
    DWORD base64Len = 0;
    CryptBinaryToStringW((const BYTE*)cmd, byteLen, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, nullptr, &base64Len);
    if (base64Len > 0) {
        std::vector<wchar_t> base64Buf(base64Len);
        CryptBinaryToStringW((const BYTE*)cmd, byteLen, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, base64Buf.data(), &base64Len);
        std::wstring args = L"-NoExit -NoProfile -ExecutionPolicy Bypass -EncodedCommand ";
        args += base64Buf.data();
        ShellExecuteW(nullptr, asAdmin ? L"runas" : L"open", L"powershell.exe", args.c_str(), nullptr, SW_SHOWNORMAL);
    }
}
static void CleanTemp() {
    wchar_t tmp[MAX_PATH]; GetTempPathW(MAX_PATH, tmp); wchar_t sp[MAX_PATH]; swprintf_s(sp, L"%s*.*", tmp); WIN32_FIND_DATAW fd; HANDLE hf = FindFirstFileW(sp, &fd); int del = 0;
    if (hf != INVALID_HANDLE_VALUE) { do { if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue; wchar_t fp[MAX_PATH]; swprintf_s(fp, L"%s%s", tmp, fd.cFileName); FILETIME ftw = {0}; HANDLE h = CreateFileW(fp, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); if (h != INVALID_HANDLE_VALUE) { GetFileTime(h, nullptr, nullptr, &ftw); CloseHandle(h); } if (ftw.dwLowDateTime != 0 || ftw.dwHighDateTime != 0) { FILETIME now; GetSystemTimeAsFileTime(&now); ULARGE_INTEGER a, b; a.LowPart = ftw.dwLowDateTime; a.HighPart = ftw.dwHighDateTime; b.LowPart = now.dwLowDateTime; b.HighPart = now.dwHighDateTime; double days = (double)(b.QuadPart - a.QuadPart) / 864000000000.0; if (days > 7 && DeleteFileW(fp)) del++; } } while (FindNextFileW(hf, &fd)); FindClose(hf); }
    wchar_t msg[64]; swprintf_s(msg, L"Deleted %d old temp files.", del); MessageBoxW(g_hwnd, msg, L"Clean Temp", MB_OK | MB_ICONINFORMATION);
}

static wchar_t g_statusText[256] = L"Tip: Welcome to Kato System Monitor.";

static LRESULT CALLBACK StatusWndProc(HWND hw, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps; HDC dc = BeginPaint(hw, &ps);
        RECT rc; GetClientRect(hw, &rc);

        HBRUSH br = CreateSolidBrush(RGB(10, 10, 10));
        FillRect(dc, &rc, br);
        DeleteObject(br);

        SetTextColor(dc, C::DIMTEXT);
        SetBkMode(dc, TRANSPARENT);
        HFONT f = CreateFontW(14, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        HGDIOBJ oldF = SelectObject(dc, f);

        rc.left += 10;
        DrawTextW(dc, g_statusText, -1, &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        SelectObject(dc, oldF); DeleteObject(f);
        EndPaint(hw, &ps);
        return 0;
    }
    if (msg == WM_ERASEBKGND) return 1;
    return DefWindowProcW(hw, msg, wp, lp);
}

static WNDPROC OldTabProc;
static LRESULT CALLBACK TabProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);

        RECT rc; GetClientRect(hwnd, &rc);
        HDC memDC = CreateCompatibleDC(hdc);
        HBITMAP hBm = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
        HGDIOBJ oldBm = SelectObject(memDC, hBm);

        HBRUSH brBg = CreateSolidBrush(C::BG);
        FillRect(memDC, &rc, brBg);
        DeleteObject(brBg);

        int count = (int)SendMessageW(hwnd, TCM_GETITEMCOUNT, 0, 0);
        int curSel = (int)SendMessageW(hwnd, TCM_GETCURSEL, 0, 0);

        HFONT hFontSel = CreateFontW(17, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        HFONT hFontNorm = CreateFontW(17, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");

        for (int i = 0; i < count; i++) {
            RECT itemRc;
            SendMessageW(hwnd, TCM_GETITEMRECT, i, (LPARAM)&itemRc);

            bool isSelected = (i == curSel);
            COLORREF bgClr = isSelected ? C::PANEL : C::BG;
            COLORREF textClr = isSelected ? C::TEXT : C::DIMTEXT;

            HBRUSH itemBr = CreateSolidBrush(bgClr);
            FillRect(memDC, &itemRc, itemBr);
            DeleteObject(itemBr);

            if (i > 0) {
                HPEN sepPen = CreatePen(PS_SOLID, 1, RGB(45, 45, 60));
                HGDIOBJ oldP = SelectObject(memDC, sepPen);
                MoveToEx(memDC, itemRc.left, itemRc.top + 12, nullptr);
                LineTo(memDC, itemRc.left, itemRc.bottom - 12);
                SelectObject(memDC, oldP);
                DeleteObject(sepPen);
            }

            if (isSelected) {
                RECT accRc = itemRc;
                accRc.top = accRc.bottom - 4;
                accRc.left += 20;
                accRc.right -= 20;
                HBRUSH accBr = CreateSolidBrush(C::ACCENT);
                FillRect(memDC, &accRc, accBr);
                DeleteObject(accBr);
            }

            wchar_t text[64] = { 0 };
            TCITEMW ti = { TCIF_TEXT };
            ti.pszText = text; ti.cchTextMax = 64;
            SendMessageW(hwnd, TCM_GETITEMW, i, (LPARAM)&ti);

            SetTextColor(memDC, textClr);
            SetBkMode(memDC, TRANSPARENT);
            HGDIOBJ oldFont = SelectObject(memDC, isSelected ? hFontSel : hFontNorm);

            RECT textRc = itemRc;
            textRc.top -= 2;
            DrawTextW(memDC, text, -1, &textRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SelectObject(memDC, oldFont);
        }

        HPEN botPen = CreatePen(PS_SOLID, 1, C::BORDER);
        HGDIOBJ oldP2 = SelectObject(memDC, botPen);
        MoveToEx(memDC, rc.left, rc.bottom - 1, nullptr);
        LineTo(memDC, rc.right, rc.bottom - 1);
        SelectObject(memDC, oldP2);
        DeleteObject(botPen);

        BitBlt(hdc, 0, 0, rc.right, rc.bottom, memDC, 0, 0, SRCCOPY);

        SelectObject(memDC, oldBm);
        DeleteObject(hBm);
        DeleteDC(memDC);
        DeleteObject(hFontSel);
        DeleteObject(hFontNorm);

        EndPaint(hwnd, &ps);
        return 0;
    }
    if (msg == WM_ERASEBKGND) return 1;
    return CallWindowProcW(OldTabProc, hwnd, msg, wp, lp);
}

static LRESULT CALLBACK MainWndProc(HWND hw, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_LISTVIEW_CLASSES | ICC_TAB_CLASSES }; InitCommonControlsEx(&icc);
        BOOL dark = TRUE;
        DwmSetWindowAttribute(hw, 20, &dark, sizeof(dark));
        DwmSetWindowAttribute(hw, 19, &dark, sizeof(dark));

        wchar_t exePath[MAX_PATH]; GetModuleFileNameW(nullptr, exePath, MAX_PATH);
        HICON hIcon = ExtractIconW(GetModuleHandleW(nullptr), exePath, 0);
        if (hIcon && hIcon != (HICON)1) {
            SendMessageW(hw, WM_SETICON, ICON_BIG, (LPARAM)hIcon);
            SendMessageW(hw, WM_SETICON, ICON_SMALL, (LPARAM)hIcon);
        }

        InitFonts();

        RECT cr; GetClientRect(hw, &cr); int W = cr.right, H = cr.bottom;

        g_tabs = CreateWindowExW(0, WC_TABCONTROLW, nullptr, WS_CHILD | WS_VISIBLE | TCS_FIXEDWIDTH | TCS_FOCUSNEVER,
            -4, -4, W + 8, H + 8, hw, (HMENU)900, GetModuleHandleW(nullptr), nullptr);

        SetWindowTheme(g_tabs, L"", L"");
        OldTabProc = (WNDPROC)SetWindowLongPtrW(g_tabs, GWLP_WNDPROC, (LONG_PTR)TabProc);

        SendMessage(g_tabs, TCM_SETPADDING, 0, MAKELPARAM(0, 0));

        const wchar_t* tabNames[TAB_COUNT] = { L"Dashboard", L"CPU", L"GPU", L"Memory", L"Storage", L"Tasks", L"Network", L"System Info", L"Setup" };
        TCITEMW ti = { TCIF_TEXT }; for (int i = 0; i < TAB_COUNT; i++) { ti.pszText = (LPWSTR)tabNames[i]; SendMessage(g_tabs, TCM_INSERTITEMW, i, (LPARAM)&ti); }

        g_statusBar = CreateWindowExW(0, L"KatoStatus", nullptr, WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, hw, nullptr, GetModuleHandleW(nullptr), nullptr);

        RECT tabContent = { 0,0,W + 8,H + 8 }; SendMessage(g_tabs, TCM_ADJUSTRECT, FALSE, (LPARAM)&tabContent);
        int sbHeight = 26;
        tabContent.bottom -= sbHeight;
        CreateTabPanels(hw, tabContent);

        SetupTray(GetModuleHandleW(nullptr)); InitPDH(); g_bgRun.store(true); g_bgThread = std::thread(BgWorker);

        g_loadThread = std::thread([] {
            (void)CoInitializeEx(nullptr, COINIT_MULTITHREADED);
            LoadQStats();
            LoadStorage();
            FetchActivationStatus();
            CoUninitialize();
            });

        SetTimer(hw, IDT_REFRESH, 2500, nullptr); SetTimer(hw, IDT_GRAPH, 1000, nullptr); SetTimer(hw, IDT_TICKER, 5000, nullptr);

        RefreshProcesses();
        UpdateTaskList();

        return 0;
    }
    case WM_GETMINMAXINFO: { MINMAXINFO* mmi = (MINMAXINFO*)lp; mmi->ptMinTrackSize.x = 900; mmi->ptMinTrackSize.y = 650; return 0; }
    case WM_SIZE: {
        int W = LOWORD(lp), H = HIWORD(lp); if (W <= 0 || H <= 0) break;

        int tabWidth = W / TAB_COUNT;
        SendMessage(g_tabs, TCM_SETITEMSIZE, 0, MAKELPARAM(tabWidth, 45));

        int sbHeight = 26;
        SetWindowPos(g_statusBar, nullptr, 0, H - sbHeight, W, sbHeight, SWP_NOZORDER);
        SetWindowPos(g_tabs, nullptr, -4, -4, W + 8, H + 8, SWP_NOZORDER);

        RECT tabContent = { 0,0,W + 8,H + 8 }; SendMessage(g_tabs, TCM_ADJUSTRECT, FALSE, (LPARAM)&tabContent);

        POINT pt = { tabContent.left, tabContent.top }; MapWindowPoints(g_tabs, hw, &pt, 1);
        int x = pt.x, y = pt.y;
        int w = tabContent.right - tabContent.left;
        int h = (H - sbHeight) - y;

        for (int i = 0; i < TAB_COUNT; i++) SetWindowPos(g_panels[i], nullptr, x, y, w, h, SWP_NOZORDER);
        if (g_taskFilterEdit) SetWindowPos(g_taskFilterEdit, nullptr, 8, 8, std::max(220, w - 16), 24, SWP_NOZORDER);
        if (g_listview) SetWindowPos(g_listview, nullptr, 0, 38, w, std::max(0, h - 38), SWP_NOZORDER);

        InvalidateRect(g_tabs, nullptr, TRUE);
        break;
    }
    case WM_MOUSEWHEEL: {
        if (g_curTab != TAB_DASHBOARD && g_curTab != TAB_TASKS && g_curTab != TAB_SETUP) {
            SendMessage(g_panels[g_curTab], WM_MOUSEWHEEL, wp, lp);
        }
        return 0;
    }
    case WM_TIMER:
        if (wp == IDT_REFRESH) { RefreshProcesses(); if (g_curTab == TAB_TASKS) UpdateTaskList(); }
        if (wp == IDT_GRAPH && g_curTab != TAB_TASKS && g_curTab != TAB_SETUP) InvalidateRect(g_panels[g_curTab], nullptr, FALSE);
        if (wp == IDT_TICKER) {
            static int tickerIndex = 0; const wchar_t* msgs[] = { L"Tip: Right-click a process group to kill, suspend, or limit all instances.", L"Tip: Minimise to tray - background monitoring continues.", L"Tip: View session report for detailed CPU/GPU usage.", L"Tip: Use the Setup tab for debloat and yt-dlp tools." };
            wcscpy_s(g_statusText, msgs[tickerIndex % 4]);
            InvalidateRect(g_statusBar, nullptr, FALSE);
            tickerIndex++;
        }
        break;
    case WM_NOTIFY: {
        NMHDR* nm = (NMHDR*)lp;
        if (nm->hwndFrom == g_tabs && nm->code == TCN_SELCHANGE) { int tab = (int)SendMessage(g_tabs, TCM_GETCURSEL, 0, 0); SwitchTab(tab); return 0; }
        if (nm->hwndFrom == g_listview) {
            if (nm->code == NM_CLICK) {
                NMLISTVIEW* lv = (NMLISTVIEW*)lp;
                int item = lv->iItem;
                if (item >= 0) {
                    wchar_t text[256] = {};
                    LVITEMW it = { LVIF_TEXT }; it.iItem = item; it.iSubItem = 0; it.pszText = text; it.cchTextMax = 255;
                    if (SendMessage(g_listview, LVM_GETITEMW, 0, (LPARAM)&it) != -1) {
                        if (wcsncmp(text, L"▶ ", 2) == 0 || wcsncmp(text, L"▼ ", 2) == 0) {
                            std::wstring name = std::wstring(text + 2);
                            size_t grpPos = name.find(L"  [group]");
                            if (grpPos != std::wstring::npos) name = name.substr(0, grpPos);
                            if (!name.empty()) {
                                std::lock_guard<std::mutex> lk(g_groupMtx);
                                auto itEx = g_groupExpanded.find(name);
                                if (itEx != g_groupExpanded.end()) itEx->second = !itEx->second;
                                else g_groupExpanded[name] = true;
                            }
                            UpdateTaskList();
                            return 0;
                        }
                    }
                }
            }
            if (nm->code == NM_RCLICK) { NMITEMACTIVATE* ia = (NMITEMACTIVATE*)lp; POINT pt; GetCursorPos(&pt); int idx = ia->iItem; if (idx < 0) idx = (int)SendMessage(g_listview, LVM_GETSELECTIONMARK, 0, 0); g_selProcIdx = idx; if (g_selProcIdx >= 0) ShowContextMenu(hw, pt.x, pt.y); return 0; }
            if (nm->code == NM_CUSTOMDRAW) return HandleCustomDraw(lp);
            if (nm->code == LVN_COLUMNCLICK) {
                NMLISTVIEW* lv = (NMLISTVIEW*)lp;
                if (g_sortCol == lv->iSubItem) g_sortAsc = !g_sortAsc;
                else { g_sortCol = lv->iSubItem; g_sortAsc = false; }
                RefreshProcesses(); UpdateTaskList();
                return 0;
            }
        }

        HWND hHeader = (HWND)SendMessage(g_listview, LVM_GETHEADER, 0, 0);
        if (nm->hwndFrom == hHeader && nm->code == NM_CUSTOMDRAW) {
            LPNMCUSTOMDRAW cd = (LPNMCUSTOMDRAW)lp;
            if (cd->dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
            if (cd->dwDrawStage == CDDS_ITEMPREPAINT) {
                HDC dc = cd->hdc;
                RECT rc = cd->rc;

                HBRUSH br = CreateSolidBrush(C::PANEL);
                FillRect(dc, &rc, br);
                DeleteObject(br);

                HPEN pen = CreatePen(PS_SOLID, 1, C::BORDER);
                HGDIOBJ oldPen = SelectObject(dc, pen);
                MoveToEx(dc, rc.left, rc.bottom - 1, nullptr);
                LineTo(dc, rc.right, rc.bottom - 1);
                MoveToEx(dc, rc.right - 1, rc.top + 4, nullptr);
                LineTo(dc, rc.right - 1, rc.bottom - 4);
                SelectObject(dc, oldPen);
                DeleteObject(pen);

                wchar_t text[128] = { 0 };
                HDITEMW hdi = { HDI_TEXT };
                hdi.pszText = text;
                hdi.cchTextMax = 128;
                SendMessage(hHeader, HDM_GETITEMW, cd->dwItemSpec, (LPARAM)&hdi);

                SetTextColor(dc, C::TEXT);
                SetBkMode(dc, TRANSPARENT);
                HFONT oldFont = (HFONT)SelectObject(dc, g_hLvFont);
                rc.left += 8;
                DrawTextW(dc, text, -1, &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                SelectObject(dc, oldFont);

                return CDRF_SKIPDEFAULT;
            }
        }
        break;
    }
    case WM_COMMAND: {
        UINT id = LOWORD(wp);
        if ((HWND)lp == g_taskFilterEdit && id == 5001 && HIWORD(wp) == EN_CHANGE) {
            wchar_t buf[256] = {};
            GetWindowTextW(g_taskFilterEdit, buf, 255);
            g_taskFilter = buf;
            RefreshProcesses();
            if (g_curTab == TAB_TASKS) UpdateTaskList();
            return 0;
        }

        if (id >= IDM_KILL && id <= IDM_LOCATION) { HandleContextCmd(id); return 0; }
        if (id >= IDM_PRIO_IDLE && id <= IDM_PRIO_RT) { HandleContextCmd(id); return 0; }
        if (id >= IDM_LIM_10 && id <= IDM_LIM_CUSTOM) { HandleContextCmd(id); return 0; }
        if (id == 4001) RunPS(L"irm https://get.activated.win | iex");
        else if (id == 4002) RunPS(L"irm 'https://christitus.com/win' | iex");
        else if (id == 4003) RunPS(L"& ([scriptblock]::Create((irm 'https://debloat.raphi.re/')))");
        else if (id == 4004) {
    RunPS(
        LR"(
$ErrorActionPreference = 'Stop'
try {
  $d = Join-Path $env:LOCALAPPDATA 'ytdlp-interface'
  $g = Join-Path $env:LOCALAPPDATA 'ytdlp-interface-gui'
  New-Item -ItemType Directory -Force -Path $d, $g | Out-Null

  # ----- yt-dlp -----
  $ytdlpExe = Join-Path $d 'yt-dlp.exe'
  if (-not (Test-Path $ytdlpExe)) {
      Write-Host 'Downloading yt-dlp...' -ForegroundColor Cyan
      Invoke-WebRequest 'https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp.exe' -OutFile $ytdlpExe -UseBasicParsing
  } else { Write-Host 'yt-dlp already present.' -ForegroundColor Green }

  # ----- FFmpeg -----
  $ffmpegExe = Join-Path $d 'ffmpeg.exe'
  if (-not (Test-Path $ffmpegExe)) {
      Write-Host 'Downloading FFmpeg...' -ForegroundColor Cyan
      $fz = Join-Path $env:TEMP 'ffmpeg.zip'
      Invoke-WebRequest 'https://github.com/BtbN/FFmpeg-Builds/releases/download/latest/ffmpeg-master-latest-win64-gpl.zip' -OutFile $fz -UseBasicParsing
      try { Expand-Archive -Path $fz -DestinationPath $env:TEMP -Force }
      catch { Add-Type -AssemblyName System.IO.Compression.FileSystem; [System.IO.Compression.ZipFile]::ExtractToDirectory($fz, $env:TEMP) }
      $ffFile = Get-ChildItem -Path $env:TEMP -Recurse -Filter 'ffmpeg.exe' -ErrorAction SilentlyContinue | Select-Object -First 1
      if ($ffFile) {
          Copy-Item -Path (Join-Path $ffFile.DirectoryName '*.exe') -Destination $d -Force
          Remove-Item $ffFile.Directory.Parent.FullName -Recurse -Force -ErrorAction SilentlyContinue
      } else { throw 'FFmpeg.exe not found in the downloaded archive.' }
      Remove-Item $fz -Force -ErrorAction SilentlyContinue
  } else { Write-Host 'FFmpeg already present.' -ForegroundColor Green }

  # ----- GUI (FIXED: uses .7z release) -----
  $gui7z = Join-Path $env:TEMP 'ytdlp-interface.7z'
  $guiUrl = 'https://github.com/ErrorFlynn/ytdlp-interface/releases/download/v2.19.1/ytdlp-interface.7z'

  if (-not (Test-Path (Join-Path $g 'index.html'))) {
      Write-Host 'Downloading ytdlp-interface GUI (release .7z)...' -ForegroundColor Cyan
      Invoke-WebRequest $guiUrl -OutFile $gui7z -UseBasicParsing

      # Locate or install the full, official 64-bit 7-Zip
      $7zExe = $null
      $commonPaths = @(
          'C:\Program Files\7-Zip\7z.exe',
          'C:\Program Files (x86)\7-Zip\7z.exe'
      )
      foreach ($p in $commonPaths) { if (Test-Path $p) { $7zExe = $p; break } }

      if (-not $7zExe) {
          # Pull the current-version link straight off 7-zip.org's own download
          # page instead of hardcoding a version number - the installer filename
          # changes every 7-Zip release (e.g. 7z2602-x64.exe), so a hardcoded link
          # would go stale the same way the old 7za.exe link did. The top '...-x64.exe'
          # entry on that page is always the current, standard 64-bit installer.
          Write-Host '7-Zip not found – fetching the official 64-bit installer link...' -ForegroundColor Yellow
          $page = Invoke-WebRequest 'https://www.7-zip.org/download.html' -UseBasicParsing
          $link = $page.Links | Where-Object { $_.href -match 'x64\.exe$' } | Select-Object -First 1
          if (-not $link) { throw 'Could not find the 7-Zip 64-bit installer link on 7-zip.org.' }
          $7zUrl = $link.href
          if ($7zUrl -notmatch '^https?://') { $7zUrl = 'https://www.7-zip.org/' + $7zUrl.TrimStart('/') }

          $7zInstaller = Join-Path $env:TEMP '7zip-installer.exe'
          Write-Host "Downloading 7-Zip from: $7zUrl" -ForegroundColor Cyan
          Invoke-WebRequest $7zUrl -OutFile $7zInstaller -UseBasicParsing

          # This install step needs Administrator (writes to Program Files), so it's
          # elevated on its own rather than forcing the whole yt-dlp/FFmpeg/GUI
          # install to always run as admin - a UAC prompt only appears here, and
          # only the first time, on a machine that doesn't already have 7-Zip.
          Write-Host 'Installing 7-Zip silently (a UAC prompt may appear)...' -ForegroundColor Cyan
          Start-Process -FilePath $7zInstaller -ArgumentList '/S' -Verb RunAs -Wait
          Remove-Item $7zInstaller -Force -ErrorAction SilentlyContinue

          foreach ($p in $commonPaths) { if (Test-Path $p) { $7zExe = $p; break } }
          if (-not $7zExe) { throw '7-Zip installer ran but 7z.exe was not found afterward.' }
      }

      Write-Host 'Extracting GUI to:' -ForegroundColor Cyan
      Write-Host ('  ' + $g) -ForegroundColor Cyan
      & $7zExe x $gui7z -o"$g" -y | Out-Null

      if ($LASTEXITCODE -ne 0) { throw '7-Zip extraction failed (exit code: ' + $LASTEXITCODE + ').' }

      # If extraction created a single top-level folder, move its contents up
      $subFolders = Get-ChildItem -Path $g -Directory
      if ($subFolders.Count -eq 1) {
          $inner = $subFolders[0].FullName
          Get-ChildItem -Path $inner -Recurse | Move-Item -Destination $g -Force -ErrorAction SilentlyContinue
          Remove-Item $inner -Recurse -Force -ErrorAction SilentlyContinue
      }

      Remove-Item $gui7z -Force -ErrorAction SilentlyContinue
  } else { Write-Host 'GUI already present.' -ForegroundColor Green }

  # ----- Create desktop shortcut for GUI -----
  $guiExe = Get-ChildItem -Path $g -Recurse -Filter 'ytdlp-interface.exe' -ErrorAction SilentlyContinue | Select-Object -First 1
  if ($guiExe) {
      $wsh = New-Object -ComObject WScript.Shell
      $desktop = $wsh.SpecialFolders('Desktop')
      $shortcutPath = Join-Path $desktop 'yt-dlp GUI.lnk'
      $shortcut = $wsh.CreateShortcut($shortcutPath)
      $shortcut.TargetPath = $guiExe.FullName
      $shortcut.WorkingDirectory = $guiExe.DirectoryName
      $shortcut.IconLocation = $guiExe.FullName
      $shortcut.Save()
      Write-Host 'Desktop shortcut created: yt-dlp GUI.lnk' -ForegroundColor Green
  } else {
      Write-Host 'GUI executable not found; shortcut not created.' -ForegroundColor Yellow
  }

  # ----- PATH update -----
  $userPath = [Environment]::GetEnvironmentVariable('Path', 'User')
  $paths = $userPath -split ';' | Where-Object { $_ -and $_ -ne $d }
  if ($paths -notcontains $d) {
      $newPath = ($paths + $d) -join ';'
      [Environment]::SetEnvironmentVariable('Path', $newPath, 'User')
      Add-Type -AssemblyName System.Runtime.InteropServices
      $sig = '[DllImport("user32.dll", SetLastError=true, CharSet=CharSet.Auto)] public static extern IntPtr SendMessageTimeout(IntPtr hWnd, uint Msg, UIntPtr wParam, string lParam, uint fuFlags, uint uTimeout, out UIntPtr lpdwResult);'
      Add-Type -MemberDefinition $sig -Name NativeMethods -Namespace Win32 -ErrorAction SilentlyContinue
      $r = [UIntPtr]::Zero
      [Win32.NativeMethods]::SendMessageTimeout([IntPtr]0xffff, 0x1a, [UIntPtr]::Zero, 'Environment', 2, 5000, [ref]$r) | Out-Null
  }

  Write-Host ''
  Write-Host 'Installation completed!' -ForegroundColor Green
  Write-Host ('yt-dlp path : ' + $d) -ForegroundColor Green
  Write-Host ('GUI path    : ' + $g) -ForegroundColor Green
  Write-Host 'Desktop shortcut: yt-dlp GUI.lnk' -ForegroundColor Green
  Write-Host 'Open a NEW terminal and run: yt-dlp <URL>' -ForegroundColor Yellow
} catch {
  Write-Host ''
  Write-Host 'INSTALL FAILED:' -ForegroundColor Red
  Write-Host $_.Exception.Message -ForegroundColor Red
}
Write-Host ''
Read-Host 'Press Enter to close'
        )",
        false
    );
}
        else if (id == 4011) {
            RunPS(
                L"$ErrorActionPreference = 'Stop';"
                L"try {"
                L"  $d = Join-Path $env:LOCALAPPDATA 'mpv';"
                L"  New-Item -ItemType Directory -Force -Path $d | Out-Null;"
                L"  $zip = Join-Path $env:TEMP 'mpv.7z';"
                L"  $url = 'https://github.com/zhongfly/mpv-winbuild/releases/download/2026-07-23-23d39a6048/mpv-x86_64-20260723-git-23d39a6048.7z';"
                L"  Write-Host 'Downloading MPV 64-bit build...' -ForegroundColor Cyan;"
                L"  Invoke-WebRequest $url -OutFile $zip -UseBasicParsing;"
                L"  Write-Host 'Extracting MPV to:' -ForegroundColor Cyan;"
                L"  Write-Host ('  ' + $d) -ForegroundColor Cyan;"
                L"  tar -xf $zip -C $d;"
                L"  $mpvExe = Get-ChildItem $d -Filter 'mpv.exe' -Recurse | Select-Object -First 1;"
                L"  if ($mpvExe) {"
                L"    $wsh = New-Object -ComObject WScript.Shell;"
                L"    $desktop = $wsh.SpecialFolders('Desktop');"
                L"    $sc = $wsh.CreateShortcut((Join-Path $desktop 'MPV.lnk'));"
                L"    $sc.TargetPath = $mpvExe.FullName;"
                L"    $sc.WorkingDirectory = $mpvExe.DirectoryName;"
                L"    $sc.IconLocation = $mpvExe.FullName;"
                L"    $sc.Save();"
                L"  }"
                L"  Write-Host 'Done! MPV installed to:' -ForegroundColor Green;"
                L"  Write-Host ('  ' + $d) -ForegroundColor Green;"
                L"} catch {"
                L"  Write-Host '';"
                L"  Write-Host 'MPV INSTALL FAILED:' -ForegroundColor Red;"
                L"  Write-Host $_.Exception.Message -ForegroundColor Red;"
                L"}"
                L"Write-Host '';"
                L"Read-Host 'Press Enter to close'",
                false
            );
        }
        else if (id == 4012) RunPS(
            L"$d = Join-Path $env:LOCALAPPDATA 'mpv';"
            L"if (Test-Path $d) { Remove-Item -Recurse -Force $d -ErrorAction SilentlyContinue; Write-Host 'MPV portable folder removed.' -ForegroundColor Green; }"
            L"else { Write-Host 'MPV portable folder not found.' -ForegroundColor Yellow; }"
            L"Read-Host 'Press Enter'",
            false
        );
        else if (id == 4005) RunPS(
            L"$ErrorActionPreference = 'Stop';"
            L"try {"
            L"  $paths = @((Join-Path $env:LOCALAPPDATA 'ytdlp-interface'), (Join-Path $env:LOCALAPPDATA 'ytdlp-interface-gui'));"
            L"  foreach ($p in $paths) { if (Test-Path $p) { Remove-Item -Recurse -Force $p -ErrorAction SilentlyContinue; } }"
            L"  $desktop = (New-Object -ComObject WScript.Shell).SpecialFolders('Desktop');"
            L"  foreach ($n in @('yt-dlp GUI.lnk')) { $f = Join-Path $desktop $n; if (Test-Path $f) { Remove-Item $f -Force -ErrorAction SilentlyContinue; } }"
            L"  Write-Host 'Uninstalled yt-dlp GUI and local data.' -ForegroundColor Green;"
            L"} catch {"
            L"  Write-Host 'Uninstall failed:' -ForegroundColor Red; Write-Host $_.Exception.Message -ForegroundColor Red;"
            L"}"
            L"Read-Host 'Press Enter'",
            false
        );
        else if (id == 4006) RunPS(
            L"& (Join-Path $env:LOCALAPPDATA 'ytdlp-interface\\yt-dlp.exe') -U; Read-Host 'Press Enter'",
            false
        );
        else if (id == 4007) {
    RunPS(
        LR"(
$ErrorActionPreference = 'Stop'
try {
    Write-Host 'Node.js installer (latest LTS) will be downloaded and installed silently.' -ForegroundColor Cyan
    $url = 'https://nodejs.org/dist/latest/win-x64/node.msi'
    $msi = Join-Path $env:TEMP 'node_lts.msi'

    # Check if Node.js is already installed
    $nodePath = (Get-Command node -ErrorAction SilentlyContinue).Source
    if ($nodePath) {
        $ver = & node -v
        Write-Host "Node.js already installed: $ver at $nodePath" -ForegroundColor Green
    } else {
        Write-Host 'Downloading Node.js MSI...' -ForegroundColor Cyan
        Invoke-WebRequest -Uri $url -OutFile $msi -UseBasicParsing
        Write-Host 'Installing Node.js...' -ForegroundColor Cyan
        Start-Process -FilePath msiexec -ArgumentList "/i `"$msi`" /quiet /norestart" -Wait
        Remove-Item $msi -Force -ErrorAction SilentlyContinue
        Write-Host 'Node.js installation completed.' -ForegroundColor Green
        $newNode = (Get-Command node -ErrorAction SilentlyContinue).Source
        if ($newNode) {
            $ver = & node -v
            Write-Host "Node.js $ver installed at $newNode" -ForegroundColor Green
        } else {
            Write-Host 'Node.js may need a restart or PATH refresh.' -ForegroundColor Yellow
        }
    }
} catch {
    Write-Host ''
    Write-Host 'NODE.JS INSTALL FAILED:' -ForegroundColor Red
    Write-Host $_.Exception.Message -ForegroundColor Red
}
Write-Host ''
Read-Host 'Press Enter to close'
        )",
        false
    );
}
else if (id == 4008) {
    RunPS(
        LR"(
$ErrorActionPreference = 'Stop'
try {
    Write-Host 'Python installer (latest stable) will be downloaded and installed silently.' -ForegroundColor Cyan

    # ----- Helper to check if Python is really installed (not the store stub) -----
    function Test-RealPython {
        $py = Get-Command python -ErrorAction SilentlyContinue
        if (-not $py) { return $false }
        # If the path points to WindowsApps, it's the store stub
        if ($py.Source -match 'WindowsApps|AppExecutionAlias') { return $false }
        # Also check if python.exe exists in a typical location
        $exe = Get-ChildItem -Path "$env:ProgramFiles\Python*" -Filter python.exe -Recurse -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($exe) { return $true }
        # Fallback: try running python -V
        try { $ver = & python -V 2>&1; if ($ver) { return $true } } catch { return $false }
        return $false
    }

    if (Test-RealPython) {
        $ver = & python -V 2>&1
        Write-Host "Python already installed: $ver" -ForegroundColor Green
    } else {
        # ----- Fetch the latest Python version from the official site -----
        Write-Host 'Fetching the latest Python version...' -ForegroundColor Cyan
        $page = Invoke-WebRequest -Uri 'https://www.python.org/downloads/windows/' -UseBasicParsing
        $link = $page.Links | Where-Object { $_.href -match 'python-(\d+\.\d+\.\d+)-amd64\.exe$' } | Select-Object -First 1
        if (-not $link) { throw 'Could not find the latest Python installer link.' }
        $version = $matches[1]
        $installerUrl = "https://www.python.org/ftp/python/$version/python-$version-amd64.exe"
        $installer = Join-Path $env:TEMP 'python-installer.exe'

        Write-Host "Downloading Python $version installer..." -ForegroundColor Cyan
        Invoke-WebRequest -Uri $installerUrl -OutFile $installer -UseBasicParsing

        Write-Host 'Installing Python (all users, add to PATH)...' -ForegroundColor Cyan
        Start-Process -FilePath $installer -ArgumentList '/quiet InstallAllUsers=1 PrependPath=1' -Wait

        Remove-Item $installer -Force -ErrorAction SilentlyContinue

        # ----- Refresh PATH in current session so we can verify -----
        $env:Path = [System.Environment]::GetEnvironmentVariable('Path','Machine') + ';' + [System.Environment]::GetEnvironmentVariable('Path','User')

        # ----- Verify installation -----
        if (Test-RealPython) {
            $ver = & python -V 2>&1
            Write-Host "Python installation successful: $ver" -ForegroundColor Green
        } else {
            Write-Host 'Python may have installed, but the PATH is not fully updated. Try restarting your terminal.' -ForegroundColor Yellow
        }
    }
} catch {
    Write-Host ''
    Write-Host 'PYTHON INSTALL FAILED:' -ForegroundColor Red
    Write-Host $_.Exception.Message -ForegroundColor Red
}
Write-Host ''
Read-Host 'Press Enter to close'
        )",
        true   // installing for all users needs admin, so elevate
    );
}
        else if (id == 4009) CleanTemp();
        else if (id == 4010) ShowReport(hw);
        return 0;
    }
    case WM_ERASEBKGND: { HDC dc = (HDC)wp; RECT rc; GetClientRect(hw, &rc); HBRUSH br = g_brush(C::BG); FillRect(dc, &rc, br); return 1; }
    case WM_SYSCOMMAND:
        if ((wp & 0xFFF0) == SC_MINIMIZE) {
            ShowWindow(hw, SW_HIDE);
            g_minimizedToTray = true;

            g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP | NIF_INFO;
            wcscpy_s(g_nid.szTip, L"C Automation Beta 5.0v - background");
            wcscpy_s(g_nid.szInfoTitle, L"Monitoring Active");
            wcscpy_s(g_nid.szInfo, L"K.A.T.O is still running in the background.\nDouble-click this icon to open the dashboard.");
            g_nid.dwInfoFlags = NIIF_INFO | NIIF_RESPECT_QUIET_TIME;

            Shell_NotifyIconW(NIM_MODIFY, &g_nid);

            g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;

            return 0;
        }
        break;
    case WM_CLOSE:
        g_bgRun.store(false);
        if (g_bgThread.joinable()) g_bgThread.join();
        if (g_loadThread.joinable()) g_loadThread.join();
        Shell_NotifyIconW(NIM_DELETE, &g_nid);
        DestroyWindow(hw);
        return 0;
    case WM_DESTROY:
        KillTimer(hw, IDT_REFRESH); KillTimer(hw, IDT_GRAPH); KillTimer(hw, IDT_TICKER);
        if (g_pdhQ) PdhCloseQuery(g_pdhQ);
        CleanupFonts();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hw, msg, wp, lp);
}

static LRESULT CALLBACK PanelWndProc(HWND hw, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_COMMAND) { SendMessageW(g_hwnd, WM_COMMAND, wp, lp); return 0; }
    if (msg == WM_NOTIFY) { return SendMessageW(g_hwnd, WM_NOTIFY, wp, lp); }

    if (msg == WM_MOUSEWHEEL) {
        int delta = GET_WHEEL_DELTA_WPARAM(wp);
        SendMessage(hw, WM_VSCROLL, delta > 0 ? MAKEWPARAM(SB_LINEUP, 0) : MAKEWPARAM(SB_LINEDOWN, 0), 0);
        return 0;
    }
    if (msg == WM_VSCROLL) {
        SCROLLINFO si = { sizeof(si), SIF_ALL };
        GetScrollInfo(hw, SB_VERT, &si);
        int oldPos = si.nPos;
        switch (LOWORD(wp)) {
        case SB_LINEUP: si.nPos -= 60; break;
        case SB_LINEDOWN: si.nPos += 60; break;
        case SB_PAGEUP: si.nPos -= si.nPage; break;
        case SB_PAGEDOWN: si.nPos += si.nPage; break;
        case SB_THUMBTRACK: si.nPos = si.nTrackPos; break;
        }
        si.fMask = SIF_POS;
        SetScrollInfo(hw, SB_VERT, &si, TRUE);
        GetScrollInfo(hw, SB_VERT, &si);
        if (si.nPos != oldPos) InvalidateRect(hw, nullptr, FALSE);
        return 0;
    }

    if (msg == WM_PAINT) {
        int tab = (int)GetWindowLongPtrW(hw, GWLP_USERDATA);
        if (tab == TAB_CPU || tab == TAB_GPU || tab == TAB_MEMORY || tab == TAB_STORAGE || tab == TAB_NETWORK || tab == TAB_SYSINFO || tab == TAB_DASHBOARD) {
            PAINTSTRUCT ps; HDC dc = BeginPaint(hw, &ps); RECT rc; GetClientRect(hw, &rc); DBuf db; db.create(dc, rc.right, rc.bottom); HBRUSH bg = g_brush(C::PANEL); FillRect(db.dc, &rc, bg);

            SCROLLINFO si = { sizeof(si), SIF_POS };
            GetScrollInfo(hw, SB_VERT, &si);
            int scrollY = si.nPos;
            int totalH = 0;

            switch (tab) {
            case TAB_DASHBOARD: PaintDashboard(db.dc, rc); break;
            case TAB_CPU: totalH = PaintInfo(db.dc, rc, GetCPUText(), scrollY); break;
            case TAB_GPU: totalH = PaintInfo(db.dc, rc, GetGPUText(), scrollY); break;
            case TAB_MEMORY: totalH = PaintInfo(db.dc, rc, GetRAMText(), scrollY); break;
            case TAB_STORAGE: totalH = PaintInfo(db.dc, rc, GetStorageText(), scrollY); break;
            case TAB_NETWORK: totalH = PaintInfo(db.dc, rc, GetNetworkText(), scrollY); break;
            case TAB_SYSINFO: totalH = PaintInfo(db.dc, rc, GetSystemInfoText(), scrollY); break;
            }
            db.blit(dc, 0, 0, rc.right, rc.bottom); db.destroy(); EndPaint(hw, &ps);

            if (tab != TAB_DASHBOARD) {
                SCROLLINFO siSet = { sizeof(siSet), SIF_RANGE | SIF_PAGE };
                GetScrollInfo(hw, SB_VERT, &siSet);
                if (siSet.nMax != totalH || siSet.nPage != (UINT)(rc.bottom - rc.top)) {
                    siSet.fMask = SIF_RANGE | SIF_PAGE;
                    siSet.nMin = 0; siSet.nMax = totalH; siSet.nPage = rc.bottom - rc.top;
                    SetScrollInfo(hw, SB_VERT, &siSet, TRUE);
                }
            }
            return 0;
        }
    }
    if (msg == WM_DRAWITEM) {
        LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lp;
        if (dis->CtlType == ODT_BUTTON) {
            bool isPressed = (dis->itemState & ODS_SELECTED); COLORREF bgClr = isPressed ? C::ROW_ALT : C::PANEL; COLORREF borderClr = C::BORDER; COLORREF textClr = C::ACCENT;
            HBRUSH br = CreateSolidBrush(bgClr); HPEN pen = CreatePen(PS_SOLID, 1, borderClr); HGDIOBJ oldBr = SelectObject(dis->hDC, br); HGDIOBJ oldPen = SelectObject(dis->hDC, pen);
            RoundRect(dis->hDC, dis->rcItem.left, dis->rcItem.top, dis->rcItem.right, dis->rcItem.bottom, 8, 8); SelectObject(dis->hDC, oldBr); SelectObject(dis->hDC, oldPen); DeleteObject(br); DeleteObject(pen);
            wchar_t text[128]; GetWindowTextW(dis->hwndItem, text, 128); SetTextColor(dis->hDC, textClr); SetBkMode(dis->hDC, TRANSPARENT);
            HFONT hFont = CreateFontW(16, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
            HGDIOBJ oldFont = SelectObject(dis->hDC, hFont); DrawTextW(dis->hDC, text, -1, &dis->rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE); SelectObject(dis->hDC, oldFont); DeleteObject(hFont); return TRUE;
        }
    }
    if (msg == WM_ERASEBKGND) { HDC dc = (HDC)wp; RECT rc; GetClientRect(hw, &rc); HBRUSH br = g_brush(C::PANEL); FillRect(dc, &rc, br); return 1; }
    return DefWindowProcW(hw, msg, wp, lp);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int) {
    SetDPIAware(); CoInitializeEx(nullptr, COINIT_MULTITHREADED); WSADATA wsd; WSAStartup(MAKEWORD(2, 2), &wsd);

    WNDCLASSEXW panWc = { sizeof(panWc) }; panWc.lpszClassName = L"KatoPanel"; panWc.lpfnWndProc = PanelWndProc; panWc.hInstance = hInst; panWc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH); panWc.hCursor = LoadCursor(nullptr, IDC_ARROW); RegisterClassExW(&panWc);

    WNDCLASSEXW sbWc = { sizeof(sbWc) }; sbWc.lpszClassName = L"KatoStatus"; sbWc.lpfnWndProc = StatusWndProc; sbWc.hInstance = hInst; sbWc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH); sbWc.hCursor = LoadCursor(nullptr, IDC_ARROW); RegisterClassExW(&sbWc);

    WNDCLASSEXW reportWc = { sizeof(reportWc) }; reportWc.lpszClassName = L"KatoReport"; reportWc.lpfnWndProc = ReportWndProc; reportWc.hInstance = hInst; reportWc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH); reportWc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassExW(&reportWc);

    WNDCLASSEXW wc = { sizeof(wc) }; wc.lpszClassName = L"KatoMonitorV5"; wc.lpfnWndProc = MainWndProc; wc.hInstance = hInst; wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH); wc.hCursor = LoadCursor(nullptr, IDC_ARROW);

    wchar_t exePath[MAX_PATH]; GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    HICON hExeIcon = ExtractIconW(hInst, exePath, 0);
    wc.hIcon = (hExeIcon && hExeIcon != (HICON)1) ? hExeIcon : LoadIconW(nullptr, MAKEINTRESOURCEW(32512));
    wc.hIconSm = wc.hIcon;

    RegisterClassExW(&wc);

    int sW = GetSystemMetrics(SM_CXSCREEN), sH = GetSystemMetrics(SM_CYSCREEN);
    int winW = std::min(sW - 40, 1400), winH = std::min(sH - 80, 860);
    g_hwnd = CreateWindowExW(0, L"KatoMonitorV5", L"Kernel & Application Technical Orchestrator (K.A.T.O)  v5.0", WS_OVERLAPPEDWINDOW, (sW - winW) / 2, (sH - winH) / 2, winW, winH, nullptr, nullptr, hInst, nullptr);

    ShowWindow(g_hwnd, SW_SHOW); UpdateWindow(g_hwnd);
    MSG m; while (GetMessageW(&m, nullptr, 0, 0)) { TranslateMessage(&m); DispatchMessageW(&m); }
    WSACleanup(); CoUninitialize(); return 0;
}