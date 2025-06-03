#include <iostream>
#include <vector>
#include <string>
#include <dxgi.h>
#include <windows.h>
#include <iphlpapi.h>
#include <tchar.h>
#include <comdef.h>
#include <Wbemidl.h>
#include <sstream>
#include <intrin.h>
#include <winioctl.h>

#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "wbemuuid.lib")

struct hwid {
    std::string cpu = "";
    std::string gpu = "";
    std::string hdd = "";
    std::string mac = "";
    std::string serial = "";
};

std::vector<std::string> get_graphics_card_info() {
    std::vector<std::string> graphics_cards;
    IDXGIFactory* p_factory;
    HRESULT hr = CreateDXGIFactory(__uuidof(IDXGIFactory), (void**)&p_factory);

    if (FAILED(hr)) {
        return graphics_cards;
    }

    for (UINT i = 0; ; ++i) {
        IDXGIAdapter* p_adapter;
        if (p_factory->EnumAdapters(i, &p_adapter) == DXGI_ERROR_NOT_FOUND) {
            break;
        }

        DXGI_ADAPTER_DESC adapter_desc;
        p_adapter->GetDesc(&adapter_desc);
        std::wstring card_name(adapter_desc.Description);

        std::string card_name_str(card_name.begin(), card_name.end());
        graphics_cards.push_back(card_name_str);

        p_adapter->Release();
    }

    p_factory->Release();
    return graphics_cards;
}

inline hwid generate_hwid() {
    hwid hwid;

    HANDLE h_device;
    STORAGE_PROPERTY_QUERY query{};
    std::vector<BYTE> buffer(4096);
    query.PropertyId = StorageDeviceProperty;
    query.QueryType = PropertyStandardQuery;
    h_device = CreateFileW(L"\\\\.\\PhysicalDrive0", 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h_device == INVALID_HANDLE_VALUE) {
        return hwid;
    }
    if (!DeviceIoControl(h_device, IOCTL_STORAGE_QUERY_PROPERTY, &query, sizeof(query), &buffer[0], (DWORD)buffer.size(), NULL, NULL)) {
        CloseHandle(h_device);
        return hwid;
    }
    STORAGE_DEVICE_DESCRIPTOR* desc = reinterpret_cast<STORAGE_DEVICE_DESCRIPTOR*>(&buffer[0]);
    char hdd_serial[128] = { 0 };
    memcpy(hdd_serial, reinterpret_cast<char*>(&buffer[0]) + desc->SerialNumberOffset, 128);
    hdd_serial[127] = '\0';
    for (unsigned int i = 0; i < 128; ++i) {
        if (hdd_serial[i] < 32 || hdd_serial[i] > 126) {
            hdd_serial[i] = '\0';
        }
    }
    CloseHandle(h_device);

    ULONG ul_out_buf_len = sizeof(IP_ADAPTER_INFO);
    PIP_ADAPTER_INFO p_adapter_info = (IP_ADAPTER_INFO*)malloc(sizeof(IP_ADAPTER_INFO));
    if (p_adapter_info == NULL) {
        return hwid;
    }
    if (GetAdaptersInfo(p_adapter_info, &ul_out_buf_len) == ERROR_BUFFER_OVERFLOW) {
        free(p_adapter_info);
        p_adapter_info = (IP_ADAPTER_INFO*)malloc(ul_out_buf_len);
        if (p_adapter_info == NULL) {
            return hwid;
        }
    }
    std::string mac_address = "";
    if (GetAdaptersInfo(p_adapter_info, &ul_out_buf_len) == NO_ERROR) {
        char buffer[18];
        sprintf_s(buffer, sizeof(buffer), "%02X:%02X:%02X:%02X:%02X:%02X",
            p_adapter_info->Address[0], p_adapter_info->Address[1],
            p_adapter_info->Address[2], p_adapter_info->Address[3],
            p_adapter_info->Address[4], p_adapter_info->Address[5]);
        mac_address = std::string(buffer);
    }
    free(p_adapter_info);

    int cpu_info[4] = { -1 };
    __cpuid(cpu_info, 0x80000000);
    unsigned int max_cpuid = cpu_info[0];
    std::string cpu_vendor = "";
    for (unsigned int i = 0x80000002; i <= 0x80000004 && i <= max_cpuid; ++i) {
        __cpuid(cpu_info, i);
        cpu_vendor += std::string((const char*)cpu_info);
    }
    cpu_vendor.erase(std::remove_if(cpu_vendor.begin(), cpu_vendor.end(),
        [](char c) { return c < 32 || c > 126; }), cpu_vendor.end());

    std::string bios_serial;
    HRESULT hres = CoInitializeEx(0, COINIT_MULTITHREADED);
    if (SUCCEEDED(hres)) {
        IWbemLocator* p_loc = NULL;
        hres = CoCreateInstance(CLSID_WbemLocator, 0, CLSCTX_INPROC_SERVER, IID_IWbemLocator, (LPVOID*)&p_loc);
        if (SUCCEEDED(hres)) {
            IWbemServices* p_svc = NULL;
            hres = p_loc->ConnectServer(_bstr_t(L"ROOT\\CIMV2"), NULL, NULL, 0, NULL, 0, 0, &p_svc);
            if (SUCCEEDED(hres)) {
                IEnumWbemClassObject* p_enumerator = NULL;
                hres = p_svc->ExecQuery(bstr_t("WQL"), bstr_t("SELECT * FROM Win32_BIOS"), WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY, NULL, &p_enumerator);
                if (SUCCEEDED(hres)) {
                    IWbemClassObject* pcls_obj = NULL;
                    ULONG u_return = 0;
                    while (p_enumerator) {
                        HRESULT hr = p_enumerator->Next(WBEM_INFINITE, 1, &pcls_obj, &u_return);
                        if (0 == u_return) break;
                        VARIANT vt_prop;
                        hr = pcls_obj->Get(L"SerialNumber", 0, &vt_prop, 0, 0);
                        bios_serial = _com_util::ConvertBSTRToString(vt_prop.bstrVal);
                        VariantClear(&vt_prop);
                        pcls_obj->Release();
                    }
                }
                p_svc->Release();
            }
            p_loc->Release();
        }
        CoUninitialize();
    }

    std::string gpu;

    for (const auto buf : get_graphics_card_info()) {
        gpu += buf + " ";
    }

    std::vector<std::string> graphics_cards = get_graphics_card_info();
    std::string gpu_info = !graphics_cards.empty() ? gpu : "";

    hwid.cpu = cpu_vendor;
    hwid.hdd = hdd_serial;
    hwid.mac = mac_address;
    hwid.serial = bios_serial;
    hwid.gpu = gpu_info;

    return hwid;
}
