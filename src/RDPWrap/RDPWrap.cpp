/*
Copyright 2025 RDP Wrapper Pro Team.
Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.

RDP Wrapper Pro - Advanced Remote Desktop Services Wrapper
Enables concurrent RDP sessions on Windows without modifying system files.
*/

#include "stdafx.h"
#include "IniFile.h"
#include "RDPWrap.h"
#include <time.h>

// Global variables
FARJMP Old_SLGetWindowsInformationDWORD, Stub_SLGetWindowsInformationDWORD;
SLGETWINDOWSINFORMATIONDWORD _SLGetWindowsInformationDWORD;
INI_FILE *IniFile = NULL;
wchar_t LogFile[256] = L"C:\\ProgramData\\RDPWrapperPro\\rdpwrap.log";
HMODULE hTermSrv = NULL;

static bool g_bInitialized = false;
static bool g_patched = false;

// SL Policy API function - this is where we hook to bypass licensing checks
extern "C" __declspec(dllexport) LONG WINAPI New_SLGetWindowsInformationDWORD(PWSTR pwszValueName, PDWORD pdwValue)
{
    // First call the original function
    LONG result = _SLGetWindowsInformationDWORD(pwszValueName, pdwValue);
    
    // Check if we need to override the value
    if (IniFile) {
        wchar_t* sectionName = NULL;
        
        // Determine which section to use based on the value name
        if (_wcsicmp(pwszValueName, L"TerminalServices-RemoteConnectionManager-AllowRemoteConnections") == 0) {
            sectionName = (wchar_t*)L"PatchCodes";
        }
        else if (_wcsicmp(pwszValueName, L"TerminalServices-RemoteConnectionManager-AllowMultipleSessions") == 0) {
            sectionName = (wchar_t*)L"PatchCodes";
            *pdwValue = 1;  // Force allow multiple sessions
            LogMessage(L"[INFO] AllowMultipleSessions = 1");
            return 0;
        }
        else if (_wcsicmp(pwszValueName, L"TerminalServices-RemoteConnectionManager-MaxUserSessions") == 0) {
            int maxSessions = IniReadInt(IniFile, L"Settings", L"MaxSessions", 999999);
            *pdwValue = (DWORD)maxSessions;
            LogMessage(L"[INFO] MaxUserSessions = %d", maxSessions);
            return 0;
        }
        else if (_wcsicmp(pwszValueName, L"TerminalServices-RemoteConnectionManager-MaxSessions") == 0) {
            int maxSessions = IniReadInt(IniFile, L"Settings", L"MaxSessions", 999999);
            *pdwValue = (DWORD)maxSessions;
            LogMessage(L"[INFO] MaxSessions = %d", maxSessions);
            return 0;
        }
        else if (_wcsicmp(pwszValueName, L"TerminalServices-RemoteConnectionManager-AllowDynReconnect") == 0) {
            *pdwValue = 1;
            return 0;
        }
        else if (_wcsicmp(pwszValueName, L"TerminalServices-RemoteConnectionManager-AllowMultimon") == 0) {
            *pdwValue = 1;
            return 0;
        }
        else if (_wcsicmp(pwszValueName, L"TerminalServices-RemoteConnectionManager-MaxIdleTime") == 0) {
            *pdwValue = 0;  // No idle timeout
            return 0;
        }
        else if (_wcsicmp(pwszValueName, L"TerminalServices-RemoteConnectionManager-MaxDisconnectTime") == 0) {
            *pdwValue = 0;  // No disconnect timeout
            return 0;
        }
        else if (_wcsicmp(pwszValueName, L"TerminalServices-RemoteConnectionManager-MaxConnectTime") == 0) {
            *pdwValue = 0;  // No connect timeout
            return 0;
        }
    }
    
    return result;
}

void LogMessage(const wchar_t* Format, ...)
{
    va_list args;
    va_start(args, Format);
    
    // Create log directory if needed
    wchar_t logDir[MAX_PATH];
    wcscpy_s(logDir, LogFile);
    wchar_t* lastSlash = wcsrchr(logDir, L'\\');
    if (lastSlash) {
        *lastSlash = L'\0';
        CreateDirectoryW(logDir, NULL);
    }
    
    // Get current time
    time_t rawtime;
    struct tm timeinfo;
    time(&rawtime);
    localtime_s(&timeinfo, &rawtime);
    
    wchar_t timeStr[64];
    wcsftime(timeStr, 64, L"%Y-%m-%d %H:%M:%S", &timeinfo);
    
    // Format message
    wchar_t buffer[1024];
    swprintf_s(buffer, L"[%s] ", timeStr);
    
    size_t prefixLen = wcslen(buffer);
    vswprintf_s(buffer + prefixLen, 1024 - prefixLen, Format, args);
    
    // Write to log file
    FILE* log = NULL;
    _wfopen_s(&log, LogFile, L"a, ccs=UTF-8");
    if (log) {
        fwprintf(log, L"%s\n", buffer);
        fclose(log);
    }
    
    va_end(args);
}

bool GetModuleVersion(LPCWSTR filePath, FILE_VERSION* pVer)
{
    if (!filePath || !pVer) return false;
    
    DWORD dwHandle;
    DWORD dwSize = GetFileVersionInfoSizeW(filePath, &dwHandle);
    if (dwSize == 0) return false;
    
    LPBYTE pBuffer = (LPBYTE)malloc(dwSize);
    if (!pBuffer) return false;
    
    if (!GetFileVersionInfoW(filePath, dwHandle, dwSize, pBuffer)) {
        free(pBuffer);
        return false;
    }
    
    VS_FIXEDFILEINFO* pFileInfo = NULL;
    UINT uLen = 0;
    if (!VerQueryValueW(pBuffer, L"\\", (LPVOID*)&pFileInfo, &uLen)) {
        free(pBuffer);
        return false;
    }
    
    pVer->wVersion.Major = HIWORD(pFileInfo->dwFileVersionMS);
    pVer->wVersion.Minor = LOWORD(pFileInfo->dwFileVersionMS);
    pVer->Release = HIWORD(pFileInfo->dwFileVersionLS);
    pVer->Build = LOWORD(pFileInfo->dwFileVersionLS);
    
    free(pBuffer);
    return true;
}

bool GetSystemVersion(FILE_VERSION* pVer)
{
    return GetModuleVersion(L"termsrv.dll", pVer);
}

PLATFORM_DWORD GetAddressOfData(DWORD pid, const char* data, size_t len)
{
    if (!data || len == 0) return 0;
    
    HANDLE hProcess = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (!hProcess) return 0;
    
    MEMORY_BASIC_INFORMATION mbi;
    BYTE* addr = NULL;
    
    while (VirtualQueryEx(hProcess, addr, &mbi, sizeof(mbi))) {
        if (mbi.State == MEM_COMMIT && mbi.Protect != PAGE_NOACCESS) {
            BYTE* buffer = (BYTE*)malloc(mbi.RegionSize);
            if (buffer) {
                SIZE_T bytesRead;
                if (ReadProcessMemory(hProcess, mbi.BaseAddress, buffer, mbi.RegionSize, &bytesRead)) {
                    for (size_t i = 0; i <= bytesRead - len; i++) {
                        if (memcmp(buffer + i, data, len) == 0) {
                            PLATFORM_DWORD result = (PLATFORM_DWORD)mbi.BaseAddress + i;
                            free(buffer);
                            CloseHandle(hProcess);
                            return result;
                        }
                    }
                }
                free(buffer);
            }
        }
        addr += mbi.RegionSize;
    }
    
    CloseHandle(hProcess);
    return 0;
}

bool ReadConfig()
{
    wchar_t iniPath[MAX_PATH];
    
    // Try Program Files first
    ExpandEnvironmentStringsW(L"%ProgramFiles%\\RDP Wrapper Pro\\rdpwrap.ini", iniPath, MAX_PATH);
    
    IniFile = IniOpen(iniPath);
    if (!IniFile) {
        // Try current directory
        GetModuleFileNameW(NULL, iniPath, MAX_PATH);
        wchar_t* lastSlash = wcsrchr(iniPath, L'\\');
        if (lastSlash) {
            wcscpy_s(lastSlash + 1, MAX_PATH - (lastSlash - iniPath) - 1, L"rdpwrap.ini");
        }
        IniFile = IniOpen(iniPath);
    }
    
    if (IniFile) {
        LogMessage(L"[INFO] Configuration loaded from: %s", IniFile->FilePath);
        return true;
    }
    
    LogMessage(L"[WARN] Could not load configuration file");
    return false;
}

bool PatchService(int SvcState)
{
    LogMessage(L"[INFO] Patching Terminal Services...");
    
    if (!IniFile) {
        if (!ReadConfig()) {
            LogMessage(L"[ERROR] Cannot patch: configuration not loaded");
            return false;
        }
    }
    
    // Get current Windows version
    FILE_VERSION sysVer;
    if (!GetSystemVersion(&sysVer)) {
        LogMessage(L"[ERROR] Cannot get termsrv.dll version");
        return false;
    }
    
    LogMessage(L"[INFO] termsrv.dll version: %d.%d.%d.%d", 
        sysVer.wVersion.Major, sysVer.wVersion.Minor, sysVer.Release, sysVer.Build);
    
    // Get patch configuration for this version
    wchar_t verSection[64];
    swprintf_s(verSection, L"%d.%d.%d.%d", 
        sysVer.wVersion.Major, sysVer.wVersion.Minor, sysVer.Release, sysVer.Build);
    
    // Check if we have configuration for this version
    const wchar_t* patchCode = IniReadString(IniFile, verSection, L"SLPolicyInternal", NULL);
    if (!patchCode || !patchCode[0]) {
        LogMessage(L"[WARN] No patch configuration for version %s, using generic method", verSection);
    }
    
    // Hook SL Policy function
    HMODULE hSLC = LoadLibraryW(L"slc.dll");
    if (!hSLC) {
        LogMessage(L"[ERROR] Cannot load slc.dll");
        return false;
    }
    
    SLGETWINDOWSINFORMATIONDWORD origFunc = 
        (SLGETWINDOWSINFORMATIONDWORD)GetProcAddress(hSLC, "SLGetWindowsInformationDWORD");
    
    if (!origFunc) {
        LogMessage(L"[ERROR] Cannot find SLGetWindowsInformationDWORD");
        return false;
    }
    
    // Store original function
    _SLGetWindowsInformationDWORD = origFunc;
    
    // Create far jump to our function
#ifdef _WIN64
    Stub_SLGetWindowsInformationDWORD.MovOp = 0x48;
    Stub_SLGetWindowsInformationDWORD.MovRegArg = 0xB8;
    Stub_SLGetWindowsInformationDWORD.MovArg = (DWORD64)New_SLGetWindowsInformationDWORD;
    Stub_SLGetWindowsInformationDWORD.PushRaxOp = 0x50;
    Stub_SLGetWindowsInformationDWORD.RetOp = 0xC3;
#else
    Stub_SLGetWindowsInformationDWORD.PushOp = 0x68;
    Stub_SLGetWindowsInformationDWORD.PushArg = (DWORD)New_SLGetWindowsInformationDWORD;
    Stub_SLGetWindowsInformationDWORD.RetOp = 0xC3;
#endif
    
    // Read original bytes
    memcpy(&Old_SLGetWindowsInformationDWORD, origFunc, sizeof(FARJMP));
    
    // Write hook
    DWORD oldProtect;
    if (!VirtualProtect(origFunc, sizeof(FARJMP), PAGE_EXECUTE_READWRITE, &oldProtect)) {
        LogMessage(L"[ERROR] Cannot change memory protection");
        return false;
    }
    
    memcpy(origFunc, &Stub_SLGetWindowsInformationDWORD, sizeof(FARJMP));
    
    VirtualProtect(origFunc, sizeof(FARJMP), oldProtect, &oldProtect);
    
    g_patched = true;
    LogMessage(L"[INFO] Terminal Services patched successfully");
    
    return true;
}

bool UnpatchService()
{
    if (!g_patched || !_SLGetWindowsInformationDWORD) return false;
    
    LogMessage(L"[INFO] Unpatching Terminal Services...");
    
    DWORD oldProtect;
    if (VirtualProtect(_SLGetWindowsInformationDWORD, sizeof(FARJMP), PAGE_EXECUTE_READWRITE, &oldProtect)) {
        memcpy(_SLGetWindowsInformationDWORD, &Old_SLGetWindowsInformationDWORD, sizeof(FARJMP));
        VirtualProtect(_SLGetWindowsInformationDWORD, sizeof(FARJMP), oldProtect, &oldProtect);
    }
    
    g_patched = false;
    LogMessage(L"[INFO] Terminal Services unpatched");
    
    return true;
}

bool UpdateINI()
{
    LogMessage(L"[INFO] Checking for INI updates...");
    
    // Download latest INI from GitHub or other source
    HINTERNET hInternet = InternetOpenW(L"RDP Wrapper Pro", INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0);
    if (!hInternet) {
        LogMessage(L"[ERROR] Cannot initialize internet connection");
        return false;
    }
    
    // Try multiple update sources
    const wchar_t* updateUrls[] = {
        L"https://raw.githubusercontent.com/sebaxakerhtc/rdpwrap.ini/master/rdpwrap.ini",
        L"https://raw.githubusercontent.com/stascorp/rdpwrap/master/res/rdpwrap.ini",
        NULL
    };
    
    bool updated = false;
    for (int i = 0; updateUrls[i] && !updated; i++) {
        HINTERNET hUrl = InternetOpenUrlW(hInternet, updateUrls[i], NULL, 0, INTERNET_FLAG_RELOAD, 0);
        if (hUrl) {
            wchar_t tempPath[MAX_PATH];
            GetTempPathW(MAX_PATH, tempPath);
            wcscat_s(tempPath, L"rdpwrap_update.ini");
            
            FILE* tempFile = NULL;
            _wfopen_s(&tempFile, tempPath, L"wb");
            if (tempFile) {
                char buffer[4096];
                DWORD bytesRead;
                while (InternetReadFile(hUrl, buffer, sizeof(buffer), &bytesRead) && bytesRead > 0) {
                    fwrite(buffer, 1, bytesRead, tempFile);
                }
                fclose(tempFile);
                
                // Replace old INI with new one
                wchar_t iniPath[MAX_PATH];
                ExpandEnvironmentStringsW(L"%ProgramFiles%\\RDP Wrapper Pro\\rdpwrap.ini", iniPath, MAX_PATH);
                
                if (CopyFileW(tempPath, iniPath, FALSE)) {
                    LogMessage(L"[INFO] INI file updated successfully from: %s", updateUrls[i]);
                    updated = true;
                }
            }
            InternetCloseHandle(hUrl);
        }
    }
    
    InternetCloseHandle(hInternet);
    
    if (!updated) {
        LogMessage(L"[WARN] Could not update INI file");
    }
    
    return updated;
}

bool InitWrapper()
{
    if (g_bInitialized) return true;
    
    // Initialize log path
    ExpandEnvironmentStringsW(L"%ProgramData%\\RDPWrapperPro\\rdpwrap.log", LogFile, 256);
    
    LogMessage(L"[INFO] RDP Wrapper Pro initializing...");
    LogMessage(L"[INFO] Version: 2.0.0");
    
    // Read configuration
    if (!ReadConfig()) {
        // Continue with defaults
    }
    
    // Patch Terminal Services
    if (!PatchService(0)) {
        LogMessage(L"[ERROR] Failed to patch Terminal Services");
        return false;
    }
    
    g_bInitialized = true;
    LogMessage(L"[INFO] RDP Wrapper Pro initialized successfully");
    
    return true;
}

void CloseWrapper()
{
    if (!g_bInitialized) return;
    
    LogMessage(L"[INFO] RDP Wrapper Pro shutting down...");
    
    UnpatchService();
    
    if (IniFile) {
        IniClose(IniFile);
        IniFile = NULL;
    }
    
    g_bInitialized = false;
    LogMessage(L"[INFO] RDP Wrapper Pro shutdown complete");
}
