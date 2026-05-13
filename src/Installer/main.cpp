/*
RDP Wrapper Pro Installer
Handles installation, uninstallation, and service management
*/

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include <shlwapi.h>

#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "advapi32.lib")

#define SERVICE_NAME L"RDPWrapperPro"
#define DISPLAY_NAME L"RDP Wrapper Pro Service"
#define SERVICE_DESC L"Enables concurrent Remote Desktop sessions on Windows"

// Default install path
#define INSTALL_PATH L"%ProgramFiles%\\RDP Wrapper Pro"
#define DLL_NAME L"RDPWrapPro.dll"

typedef int (WINAPI *MSG_SENDER)(const wchar_t* Format, ...);

static bool g_bElevated = false;
static wchar_t g_InstallPath[MAX_PATH] = {0};

bool IsElevated()
{
    BOOL elevated = FALSE;
    HANDLE hToken = NULL;
    
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken)) {
        TOKEN_ELEVATION elevation;
        DWORD cbSize = sizeof(TOKEN_ELEVATION);
        if (GetTokenInformation(hToken, TokenElevation, &elevation, sizeof(elevation), &cbSize)) {
            elevated = elevation.TokenIsElevated;
        }
        CloseHandle(hToken);
    }
    
    return elevated != 0;
}

bool IsServiceInstalled()
{
    SC_HANDLE hSCM = OpenSCManager(NULL, NULL, SC_MANAGER_CONNECT);
    if (!hSCM) return false;
    
    SC_HANDLE hService = OpenServiceW(hSCM, SERVICE_NAME, SERVICE_QUERY_STATUS);
    if (hService) {
        CloseServiceHandle(hService);
        CloseServiceHandle(hSCM);
        return true;
    }
    
    CloseServiceHandle(hSCM);
    return false;
}

bool StopService()
{
    SC_HANDLE hSCM = OpenSCManager(NULL, NULL, SC_MANAGER_CONNECT);
    if (!hSCM) return false;
    
    SC_HANDLE hService = OpenServiceW(hSCM, SERVICE_NAME, SERVICE_STOP | SERVICE_QUERY_STATUS);
    if (!hService) {
        CloseServiceHandle(hSCM);
        return false;
    }
    
    SERVICE_STATUS status;
    ControlService(hService, SERVICE_CONTROL_STOP, &status);
    
    // Wait for service to stop
    int retries = 30;
    while (retries-- > 0) {
        Sleep(1000);
        if (!QueryServiceStatus(hService, &status)) break;
        if (status.dwCurrentState == SERVICE_STOPPED) break;
    }
    
    CloseServiceHandle(hService);
    CloseServiceHandle(hSCM);
    
    return (retries > 0);
}

bool StartService()
{
    SC_HANDLE hSCM = OpenSCManager(NULL, NULL, SC_MANAGER_CONNECT);
    if (!hSCM) return false;
    
    SC_HANDLE hService = OpenServiceW(hSCM, SERVICE_NAME, SERVICE_START);
    if (!hService) {
        CloseServiceHandle(hSCM);
        return false;
    }
    
    BOOL result = ::StartServiceW(hService, 0, NULL);
    
    CloseServiceHandle(hService);
    CloseServiceHandle(hSCM);
    
    return result != FALSE;
}

bool InstallService()
{
    wchar_t servicePath[MAX_PATH];
    swprintf_s(servicePath, L"%%SystemRoot%%\\System32\\svchost.exe -k termsvcs");
    
    SC_HANDLE hSCM = OpenSCManager(NULL, NULL, SC_MANAGER_CREATE_SERVICE);
    if (!hSCM) {
        wprintf(L"[ERROR] Cannot open Service Control Manager (error %d)\n", GetLastError());
        return false;
    }
    
    // Remove existing service first
    if (IsServiceInstalled()) {
        StopService();
        
        SC_HANDLE hOldService = OpenServiceW(hSCM, SERVICE_NAME, DELETE);
        if (hOldService) {
            DeleteService(hOldService);
            CloseServiceHandle(hOldService);
            Sleep(1000);
        }
    }
    
    // Create service
    SC_HANDLE hService = CreateServiceW(
        hSCM,
        SERVICE_NAME,
        DISPLAY_NAME,
        SERVICE_ALL_ACCESS,
        SERVICE_WIN32_SHARE_PROCESS,
        SERVICE_AUTO_START,
        SERVICE_ERROR_NORMAL,
        servicePath,
        L"NetworkService",
        NULL,
        NULL,
        NULL,
        NULL
    );
    
    if (!hService) {
        DWORD err = GetLastError();
        if (err == ERROR_SERVICE_EXISTS) {
            hService = OpenServiceW(hSCM, SERVICE_NAME, SERVICE_ALL_ACCESS);
        }
        if (!hService) {
            wprintf(L"[ERROR] Cannot create service (error %d)\n", err);
            CloseServiceHandle(hSCM);
            return false;
        }
    }
    
    // Set service description
    SERVICE_DESCRIPTIONW desc;
    desc.lpDescription = (LPWSTR)SERVICE_DESC;
    ChangeServiceConfig2W(hService, SERVICE_CONFIG_DESCRIPTION, &desc);
    
    CloseServiceHandle(hService);
    CloseServiceHandle(hSCM);
    
    return true;
}

bool RemoveService()
{
    StopService();
    
    SC_HANDLE hSCM = OpenSCManager(NULL, NULL, SC_MANAGER_CONNECT);
    if (!hSCM) return false;
    
    SC_HANDLE hService = OpenServiceW(hSCM, SERVICE_NAME, DELETE);
    if (!hService) {
        CloseServiceHandle(hSCM);
        return false;
    }
    
    BOOL result = DeleteService(hService);
    
    CloseServiceHandle(hService);
    CloseServiceHandle(hSCM);
    
    return result != FALSE;
}

bool CopyFiles()
{
    // Create install directory
    CreateDirectoryW(g_InstallPath, NULL);
    
    // Get source path (same directory as installer)
    wchar_t srcPath[MAX_PATH];
    GetModuleFileNameW(NULL, srcPath, MAX_PATH);
    wchar_t* lastSlash = wcsrchr(srcPath, L'\\');
    if (lastSlash) {
        *(lastSlash + 1) = L'\0';
    }
    
    // Files to copy
    const wchar_t* files[] = {
        L"RDPWrapPro.dll",
        L"RDPWInst.exe",
        L"RDPConf.exe",
        L"RDPCheck.exe",
        L"autoupdate.bat",
        L"rdpwrap.ini",
        NULL
    };
    
    bool allCopied = true;
    for (int i = 0; files[i]; i++) {
        wchar_t src[MAX_PATH], dst[MAX_PATH];
        swprintf_s(src, L"%s%s", srcPath, files[i]);
        swprintf_s(dst, L"%s\\%s", g_InstallPath, files[i]);
        
        if (PathFileExistsW(src)) {
            if (!CopyFileW(src, dst, FALSE)) {
                wprintf(L"[WARN] Cannot copy %s (error %d)\n", files[i], GetLastError());
                allCopied = false;
            } else {
                wprintf(L"[OK] Copied %s\n", files[i]);
            }
        }
    }
    
    return allCopied;
}

bool RemoveFiles()
{
    // Remove all files in install directory
    wchar_t searchPath[MAX_PATH];
    swprintf_s(searchPath, L"%s\\*", g_InstallPath);
    
    WIN32_FIND_DATAW findData;
    HANDLE hFind = FindFirstFileW(searchPath, &findData);
    
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if (wcscmp(findData.cFileName, L".") != 0 && wcscmp(findData.cFileName, L"..") != 0) {
                wchar_t filePath[MAX_PATH];
                swprintf_s(filePath, L"%s\\%s", g_InstallPath, findData.cFileName);
                DeleteFileW(filePath);
            }
        } while (FindNextFileW(hFind, &findData));
        FindClose(hFind);
    }
    
    // Remove directory
    return RemoveDirectoryW(g_InstallPath) != FALSE;
}

bool ConfigureRegistry()
{
    HKEY hKey;
    
    // Enable Remote Desktop
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, 
        L"SYSTEM\\CurrentControlSet\\Control\\Terminal Server", 
        0, KEY_SET_VALUE, &hKey) == ERROR_SUCCESS) {
        
        DWORD value = 0;
        RegSetValueExW(hKey, L"fDenyTSConnections", 0, REG_DWORD, (BYTE*)&value, sizeof(DWORD));
        RegSetValueExW(hKey, L"fSingleSessionPerUser", 0, REG_DWORD, (BYTE*)&value, sizeof(DWORD));
        RegCloseKey(hKey);
    }
    
    // Configure RDP Wrapper registry settings
    if (RegCreateKeyExW(HKEY_LOCAL_MACHINE,
        L"SOFTWARE\\RDP Wrapper Pro",
        0, NULL, REG_OPTION_NON_VOLATILE, KEY_ALL_ACCESS, NULL, &hKey, NULL) == ERROR_SUCCESS) {
        
        DWORD installed = 1;
        RegSetValueExW(hKey, L"Installed", 0, REG_DWORD, (BYTE*)&installed, sizeof(DWORD));
        RegSetValueExW(hKey, L"InstallPath", 0, REG_SZ, (BYTE*)g_InstallPath, (DWORD)(wcslen(g_InstallPath) + 1) * sizeof(wchar_t));
        RegCloseKey(hKey);
    }
    
    return true;
}

bool RemoveRegistry()
{
    RegDeleteTreeW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\RDP Wrapper Pro");
    return true;
}

bool ConfigureFirewall()
{
    // Add firewall exception for RDP (port 3389)
    system("netsh advfirewall firewall set rule group=\"remote desktop\" new enable=yes >nul 2>&1");
    return true;
}

bool Install()
{
    wprintf(L"========================================\n");
    wprintf(L"   RDP Wrapper Pro Installer v2.0\n");
    wprintf(L"========================================\n\n");
    
    // Check admin rights
    if (!IsElevated()) {
        wprintf(L"[ERROR] Administrator rights required!\n");
        wprintf(L"Please right-click and select 'Run as administrator'\n");
        return false;
    }
    
    // Get install path
    ExpandEnvironmentStringsW(INSTALL_PATH, g_InstallPath, MAX_PATH);
    
    wprintf(L"[INFO] Install path: %s\n\n", g_InstallPath);
    
    // Stop existing service
    if (IsServiceInstalled()) {
        wprintf(L"[INFO] Stopping existing service...\n");
        StopService();
    }
    
    // Copy files
    wprintf(L"[INFO] Copying files...\n");
    if (!CopyFiles()) {
        wprintf(L"[WARN] Some files could not be copied\n");
    }
    wprintf(L"\n");
    
    // Install service
    wprintf(L"[INFO] Installing service...\n");
    if (!InstallService()) {
        wprintf(L"[ERROR] Service installation failed!\n");
        return false;
    }
    wprintf(L"[OK] Service installed\n\n");
    
    // Configure registry
    wprintf(L"[INFO] Configuring registry...\n");
    ConfigureRegistry();
    wprintf(L"[OK] Registry configured\n\n");
    
    // Configure firewall
    wprintf(L"[INFO] Configuring firewall...\n");
    ConfigureFirewall();
    wprintf(L"[OK] Firewall configured\n\n");
    
    // Start service
    wprintf(L"[INFO] Starting service...\n");
    if (!StartService()) {
        wprintf(L"[WARN] Could not start service immediately\n");
        wprintf(L"       The wrapper will be active after next reboot\n");
    } else {
        wprintf(L"[OK] Service started\n");
    }
    
    wprintf(L"\n========================================\n");
    wprintf(L"   Installation completed!\n");
    wprintf(L"========================================\n");
    wprintf(L"\nPress any key to exit...\n");
    _getwch();
    
    return true;
}

bool Uninstall()
{
    wprintf(L"========================================\n");
    wprintf(L"   RDP Wrapper Pro Uninstaller v2.0\n");
    wprintf(L"========================================\n\n");
    
    // Check admin rights
    if (!IsElevated()) {
        wprintf(L"[ERROR] Administrator rights required!\n");
        return false;
    }
    
    // Get install path
    ExpandEnvironmentStringsW(INSTALL_PATH, g_InstallPath, MAX_PATH);
    
    // Remove service
    wprintf(L"[INFO] Removing service...\n");
    if (!RemoveService()) {
        wprintf(L"[WARN] Service removal had issues\n");
    } else {
        wprintf(L"[OK] Service removed\n");
    }
    
    // Remove registry
    wprintf(L"[INFO] Cleaning registry...\n");
    RemoveRegistry();
    wprintf(L"[OK] Registry cleaned\n");
    
    // Remove files
    wprintf(L"[INFO] Removing files...\n");
    if (!RemoveFiles()) {
        wprintf(L"[WARN] Some files could not be removed\n");
    } else {
        wprintf(L"[OK] Files removed\n");
    }
    
    wprintf(L"\n========================================\n");
    wprintf(L"   Uninstallation completed!\n");
    wprintf(L"========================================\n");
    
    return true;
}

void PrintUsage()
{
    wprintf(L"Usage: RDPWInst.exe [option]\n\n");
    wprintf(L"Options:\n");
    wprintf(L"  -i    Install RDP Wrapper Pro\n");
    wprintf(L"  -u    Uninstall RDP Wrapper Pro\n");
    wprintf(L"  -r    Restart service\n");
    wprintf(L"  -s    Stop service\n");
    wprintf(L"  -t    Start service\n");
    wprintf(L"  -h    Show this help\n");
    wprintf(L"\nIf no option is provided, installer will run\n");
}

int wmain(int argc, wchar_t* argv[])
{
    // Set console output to Unicode
    _setmode(_fileno(stdout), _O_U16TEXT);
    
    if (argc > 1) {
        if (wcscmp(argv[1], L"-u") == 0 || wcscmp(argv[1], L"/u") == 0) {
            return Uninstall() ? 0 : 1;
        }
        else if (wcscmp(argv[1], L"-r") == 0 || wcscmp(argv[1], L"/r") == 0) {
            StopService();
            Sleep(1000);
            return StartService() ? 0 : 1;
        }
        else if (wcscmp(argv[1], L"-s") == 0 || wcscmp(argv[1], L"/s") == 0) {
            return StopService() ? 0 : 1;
        }
        else if (wcscmp(argv[1], L"-t") == 0 || wcscmp(argv[1], L"/t") == 0) {
            return StartService() ? 0 : 1;
        }
        else if (wcscmp(argv[1], L"-h") == 0 || wcscmp(argv[1], L"/?") == 0 || wcscmp(argv[1], L"--help") == 0) {
            PrintUsage();
            return 0;
        }
    }
    
    // Default: install
    return Install() ? 0 : 1;
}
