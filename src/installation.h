#pragma once
#include <windows.h>
#include <string>
#include "version.h"

namespace installation {
// In-app updates replace only the executable. Refresh Windows' Installed apps
// entry on the next launch, but never let a portable copy change that entry.
inline bool synchronize(const std::wstring& exe) {
    constexpr auto key=L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\CostaYannakis.Drawdrey_is1";
    wchar_t location[32768]={};
    DWORD bytes=sizeof(location);
    if(RegGetValueW(HKEY_CURRENT_USER,key,L"InstallLocation",RRF_RT_REG_SZ,nullptr,location,&bytes)!=ERROR_SUCCESS)
        return false;
    std::wstring path(location);
    if(path.empty())return false;
    if(path.back()!=L'\\')path+=L'\\';
    path+=L"Drawdrey.exe";
    if(_wcsicmp(path.c_str(),exe.c_str()))return false;

    constexpr wchar_t version[]=L"" DRAWDREY_VERSION;
    wchar_t current[64]={};
    bytes=sizeof(current);
    if(RegGetValueW(HKEY_CURRENT_USER,key,L"DisplayVersion",RRF_RT_REG_SZ,nullptr,current,&bytes)!=ERROR_SUCCESS
       || wcscmp(current,version)) {
        HKEY entry=nullptr;
        if(RegOpenKeyExW(HKEY_CURRENT_USER,key,0,KEY_SET_VALUE,&entry)==ERROR_SUCCESS) {
            RegSetValueExW(entry,L"DisplayVersion",0,REG_SZ,reinterpret_cast<const BYTE*>(version),sizeof(version));
            RegCloseKey(entry);
        }
    }
    return true;
}

// Windows GUI applications can still write to a caller's redirected stdout.
inline int printVersion(bool installed) {
    std::string info="Drawdrey " DRAWDREY_VERSION " (build "+std::to_string(DRAWDREY_BUILD)
        +(installed?", installed)\r\n":", portable)\r\n");
    DWORD n=0;
    return WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),info.data(),DWORD(info.size()),&n,nullptr) && n==info.size()?0:1;
}
}
