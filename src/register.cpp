#include "common/guids.h"

#include <msctf.h>
#include <windows.h>

#include <string>

extern "C" IMAGE_DOS_HEADER __ImageBase;

extern "C" __declspec(dllexport) HRESULT __stdcall DllRegisterServer() {
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) {
        return E_FAIL;
    }

    wchar_t module_path[MAX_PATH]{};
    HMODULE module = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&__ImageBase), &module)) {
        CoUninitialize();
        return HRESULT_FROM_WIN32(GetLastError());
    }
    if (!GetModuleFileNameW(module, module_path, MAX_PATH)) {
        CoUninitialize();
        return HRESULT_FROM_WIN32(GetLastError());
    }

    HKEY clsid_root = nullptr;
    const std::wstring clsid_key = L"Software\\Classes\\CLSID\\{579546C3-54A7-4FDD-9681-67DE1678B1B0}";
    if (RegCreateKeyExW(HKEY_CURRENT_USER, clsid_key.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &clsid_root, nullptr) != ERROR_SUCCESS) {
        CoUninitialize();
        return E_FAIL;
    }

    const std::wstring description = L"Shuime Chinese Traditional Pinyin IME";
    RegSetValueExW(clsid_root, nullptr, 0, REG_SZ,
                   reinterpret_cast<const BYTE*>(description.c_str()),
                   static_cast<DWORD>((description.size() + 1) * sizeof(wchar_t)));

    HKEY inproc = nullptr;
    if (RegCreateKeyExW(clsid_root, L"InprocServer32", 0, nullptr, 0, KEY_WRITE, nullptr, &inproc, nullptr) == ERROR_SUCCESS) {
        const std::wstring threading = L"Both";
        RegSetValueExW(inproc, nullptr, 0, REG_SZ,
                       reinterpret_cast<const BYTE*>(module_path),
                       static_cast<DWORD>((wcslen(module_path) + 1) * sizeof(wchar_t)));
        RegSetValueExW(inproc, L"ThreadingModel", 0, REG_SZ,
                       reinterpret_cast<const BYTE*>(threading.c_str()),
                       static_cast<DWORD>((threading.size() + 1) * sizeof(wchar_t)));
        RegCloseKey(inproc);
    }
    RegCloseKey(clsid_root);

    ITfInputProcessorProfiles* profiles = nullptr;
    HRESULT hr = TF_CreateInputProcessorProfiles(&profiles);
    if (SUCCEEDED(hr) && profiles) {
        const LANGID langid = MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_TRADITIONAL);
        const std::wstring profile_name = L"Shuime Pinyin";
        profiles->Register(CLSID_ShuimeTextService);
        profiles->AddLanguageProfile(CLSID_ShuimeTextService, langid, GUID_ShuimeLanguageProfile,
                                     profile_name.c_str(), static_cast<ULONG>(profile_name.size()),
                                     module_path, 0, 0);
        profiles->Release();
    }

    CoUninitialize();
    return S_OK;
}

extern "C" __declspec(dllexport) HRESULT __stdcall DllUnregisterServer() {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const std::wstring clsid_key = L"Software\\Classes\\CLSID\\{579546C3-54A7-4FDD-9681-67DE1678B1B0}";
    RegDeleteTreeW(HKEY_CURRENT_USER, clsid_key.c_str());

    ITfInputProcessorProfiles* profiles = nullptr;
    HRESULT hr = TF_CreateInputProcessorProfiles(&profiles);
    if (SUCCEEDED(hr) && profiles) {
        const LANGID langid = MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_TRADITIONAL);
        profiles->Unregister(CLSID_ShuimeTextService);
        profiles->RemoveLanguageProfile(CLSID_ShuimeTextService, langid, GUID_ShuimeLanguageProfile);
        profiles->Release();
    }

    CoUninitialize();
    return S_OK;
}
