/*
RDP Wrapper Pro - Auto Updater
Downloads latest rdpwrap.ini from GitHub and updates local copy
*/

#include <windows.h>
#include <wininet.h>
#include <stdio.h>
#include <wchar.h>
#include <shlwapi.h>

#pragma comment(lib, "wininet.lib")
#pragma comment(lib, "shlwapi.lib")

#define APP_NAME L"RDP Wrapper Pro Auto Updater"
#define INI_FILENAME L"rdpwrap.ini"

// Update sources - multiple mirrors for reliability
const wchar_t* UPDATE_URLS[] = {
    L"https://raw.githubusercontent.com/sebaxakerhtc/rdpwrap.ini/master/rdpwrap.ini",
    L"https://raw.githubusercontent.com/stascorp/rdpwrap/master/res/rdpwrap.ini",
    L"https://raw.githubusercontent.com/affinityv/INI-RDPWRAP/master/rdpwrap.ini",
    NULL
};

wchar_t g_LogBuffer[65536] = {0};

void LogMessage(const wchar_t* format, ...)
{
    va_list args;
    va_start(args, format);
    
    wchar_t buffer[2048];
    vswprintf_s(buffer, format, args);
    
    wprintf(L"%s\n", buffer);
    
    // Append to log buffer
    size_t currentLen = wcslen(g_LogBuffer);
    if (currentLen < 65536 - 2048) {
        swprintf_s(g_LogBuffer + currentLen, 65536 - currentLen, L"%s\r\n", buffer);
    }
    
    va_end(args);
}

bool DownloadFile(const wchar_t* url, const wchar_t* localPath)
{
    LogMessage(L"Downloading from: %s", url);
    
    HINTERNET hInternet = InternetOpenW(L"RDPWrapperProUpdater/2.0", 
        INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0);
    if (!hInternet) {
        LogMessage(L"[ERROR] Cannot initialize WinInet (error %d)", GetLastError());
        return false;
    }
    
    // Set timeouts
    InternetSetOptionW(hInternet, INTERNET_OPTION_CONNECT_TIMEOUT, 
        (void*)&(DWORD){30000}, sizeof(DWORD));
    InternetSetOptionW(hInternet, INTERNET_OPTION_SEND_TIMEOUT, 
        (void*)&(DWORD){30000}, sizeof(DWORD));
    InternetSetOptionW(hInternet, INTERNET_OPTION_RECEIVE_TIMEOUT, 
        (void*)&(DWORD){30000}, sizeof(DWORD));
    
    HINTERNET hUrl = InternetOpenUrlW(hInternet, url, NULL, 0, 
        INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE | INTERNET_FLAG_SECURE, 0);
    if (!hUrl) {
        LogMessage(L"[ERROR] Cannot open URL (error %d)", GetLastError());
        InternetCloseHandle(hInternet);
        return false;
    }
    
    // Check HTTP status
    DWORD statusCode = 0;
    DWORD statusSize = sizeof(DWORD);
    HttpQueryInfoW(hUrl, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, 
        &statusCode, &statusSize, NULL);
    
    if (statusCode != 200) {
        LogMessage(L"[ERROR] HTTP status: %d", statusCode);
        InternetCloseHandle(hUrl);
        InternetCloseHandle(hInternet);
        return false;
    }
    
    // Create temp file
    FILE* tempFile = NULL;
    _wfopen_s(&tempFile, localPath, L"wb");
    if (!tempFile) {
        LogMessage(L"[ERROR] Cannot create temp file");
        InternetCloseHandle(hUrl);
        InternetCloseHandle(hInternet);
        return false;
    }
    
    // Download content
    char buffer[8192];
    DWORD bytesRead;
    DWORD totalBytes = 0;
    bool success = false;
    
    while (InternetReadFile(hUrl, buffer, sizeof(buffer), &bytesRead) && bytesRead > 0) {
        if (fwrite(buffer, 1, bytesRead, tempFile) != bytesRead) {
            LogMessage(L"[ERROR] Write failed");
            fclose(tempFile);
            InternetCloseHandle(hUrl);
            InternetCloseHandle(hInternet);
            return false;
        }
        totalBytes += bytesRead;
    }
    
    fclose(tempFile);
    InternetCloseHandle(hUrl);
    InternetCloseHandle(hInternet);
    
    if (totalBytes > 1000) {  // Sanity check - valid INI should be at least 1KB
        LogMessage(L"[OK] Downloaded %d bytes", totalBytes);
        success = true;
    } else {
        LogMessage(L"[ERROR] Downloaded file too small (%d bytes)", totalBytes);
        DeleteFileW(localPath);
    }
    
    return success;
}

bool StopService()
{
    SC_HANDLE hSCM = OpenSCManager(NULL, NULL, SC_MANAGER_CONNECT);
    if (!hSCM) return false;
    
    SC_HANDLE hService = OpenServiceW(hSCM, L"TermService", SERVICE_STOP | SERVICE_QUERY_STATUS);
    if (!hService) {
        CloseServiceHandle(hSCM);
        return false;
    }
    
    SERVICE_STATUS status;
    ControlService(hService, SERVICE_CONTROL_STOP, &status);
    
    // Wait for stop
    int retries = 30;
    while (retries-- > 0) {
        Sleep(1000);
        if (!QueryServiceStatus(hService, &status)) break;
        if (status.dwCurrentState == SERVICE_STOPPED) break;
    }
    
    CloseServiceHandle(hService);
    CloseServiceHandle(hSCM);
    
    return retries > 0;
}

bool StartService()
{
    SC_HANDLE hSCM = OpenSCManager(NULL, NULL, SC_MANAGER_CONNECT);
    if (!hSCM) return false;
    
    SC_HANDLE hService = OpenServiceW(hSCM, L"TermService", SERVICE_START);
    if (!hService) {
        CloseServiceHandle(hSCM);
        return false;
    }
    
    BOOL result = ::StartServiceW(hService, 0, NULL);
    
    CloseServiceHandle(hService);
    CloseServiceHandle(hSCM);
    
    return result != FALSE;
}

bool UpdateINI()
{
    LogMessage(L"========================================");
    LogMessage(L"   RDP Wrapper Pro Auto Updater v2.0");
    LogMessage(L"========================================\n");
    
    // Check admin rights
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
    
    if (!elevated) {
        LogMessage(L"[WARN] Not running as administrator");
        LogMessage(L"       Some operations may fail.\n");
    }
    
    // Get install path
    wchar_t installPath[MAX_PATH];
    ExpandEnvironmentStringsW(L"%ProgramFiles%\\RDP Wrapper Pro", installPath, MAX_PATH);
    
    wchar_t iniPath[MAX_PATH];
    swprintf_s(iniPath, L"%s\\%s", installPath, INI_FILENAME);
    
    // Check if installed
    if (!PathFileExistsW(iniPath)) {
        // Try current directory
        GetModuleFileNameW(NULL, iniPath, MAX_PATH);
        wchar_t* slash = wcsrchr(iniPath, L'\\');
        if (slash) {
            wcscpy_s(slash + 1, MAX_PATH - (slash - iniPath), INI_FILENAME);
        }
    }
    
    LogMessage(L"Target INI: %s\n", iniPath);
    
    // Create temp file path
    wchar_t tempPath[MAX_PATH];
    GetTempPathW(MAX_PATH, tempPath);
    swprintf_s(tempPath, L"%srdpwrap_update.ini", tempPath);
    
    // Try each update source
    bool downloaded = false;
    for (int i = 0; UPDATE_URLS[i] && !downloaded; i++) {
        LogMessage(L"Trying source %d...", i + 1);
        downloaded = DownloadFile(UPDATE_URLS[i], tempPath);
        if (!downloaded) {
            LogMessage(L"");
        }
    }
    
    if (!downloaded) {
        LogMessage(L"\n[ERROR] Failed to download from all sources!");
        return false;
    }
    
    // Validate downloaded file
    LogMessage(L"\nValidating downloaded INI...");
    
    // Check if it contains expected sections
    FILE* checkFile = NULL;
    _wfopen_s(&checkFile, tempPath, L"r");
    if (checkFile) {
        char line[1024];
        bool hasSections = false;
        int lineCount = 0;
        
        while (fgets(line, sizeof(line), checkFile) && lineCount < 50) {
            lineCount++;
            if (line[0] == '[') {
                hasSections = true;
                break;
            }
        }
        fclose(checkFile);
        
        if (!hasSections) {
            LogMessage(L"[ERROR] Downloaded file is not a valid INI!");
            DeleteFileW(tempPath);
            return false;
        }
    }
    
    LogMessage(L"[OK] INI file is valid\n");
    
    // Stop service before replacing file
    LogMessage(L"Stopping Terminal Services...");
    bool serviceStopped = StopService();
    if (serviceStopped) {
        LogMessage(L"[OK] Service stopped\n");
    } else {
        LogMessage(L"[WARN] Could not stop service (may not be running)\n");
    }
    
    // Backup old INI
    wchar_t backupPath[MAX_PATH];
    swprintf_s(backupPath, L"%s.bak", iniPath);
    
    if (PathFileExistsW(iniPath)) {
        LogMessage(L"Creating backup...");
        if (CopyFileW(iniPath, backupPath, FALSE)) {
            LogMessage(L"[OK] Backup created: %s\n", backupPath);
        } else {
            LogMessage(L"[WARN] Could not create backup\n");
        }
    }
    
    // Replace INI file
    LogMessage(L"Updating INI file...");
    
    // Try multiple times (file may be locked)
    bool replaced = false;
    for (int retry = 0; retry < 5 && !replaced; retry++) {
        if (retry > 0) {
            LogMessage(L"  Retry %d/5...", retry);
            Sleep(2000);
        }
        
        // Ensure directory exists
        wchar_t dirPath[MAX_PATH];
        wcscpy_s(dirPath, iniPath);
        wchar_t* lastSlash = wcsrchr(dirPath, L'\\');
        if (lastSlash) {
            *lastSlash = L'\0';
            CreateDirectoryW(dirPath, NULL);
        }
        
        if (CopyFileW(tempPath, iniPath, FALSE)) {
            replaced = true;
        }
    }
    
    // Cleanup temp file
    DeleteFileW(tempPath);
    
    if (!replaced) {
        LogMessage(L"[ERROR] Cannot replace INI file!");
        LogMessage(L"       Try running as administrator.");
        
        // Restart service if we stopped it
        if (serviceStopped) {
            LogMessage(L"\nRestarting service...");
            StartService();
        }
        return false;
    }
    
    LogMessage(L"[OK] INI file updated successfully!\n");
    
    // Restart service
    if (serviceStopped) {
        LogMessage(L"Restarting Terminal Services...");
        if (StartService()) {
            LogMessage(L"[OK] Service restarted\n");
        } else {
            LogMessage(L"[WARN] Could not restart service");
            LogMessage(L"       Please restart manually or reboot.\n");
        }
    }
    
    LogMessage(L"========================================");
    LogMessage(L"   Update completed successfully!");
    LogMessage(L"========================================");
    
    return true;
}

void SaveLog()
{
    wchar_t logPath[MAX_PATH];
    ExpandEnvironmentStringsW(L"%ProgramData%\\RDPWrapperPro\\update.log", logPath, MAX_PATH);
    
    wchar_t* logDir = _wcsdup(logPath);
    wchar_t* slash = wcsrchr(logDir, L'\\');
    if (slash) {
        *slash = L'\0';
        CreateDirectoryW(logDir, NULL);
    }
    free(logDir);
    
    FILE* logFile = NULL;
    _wfopen_s(&logFile, logPath, L"a, ccs=UTF-8");
    if (logFile) {
        fwprintf(logFile, L"\n=== Update %s ===\n", g_LogBuffer);
        fclose(logFile);
    }
}

int wmain(int argc, wchar_t* argv[])
{
    // Set console mode for Unicode
    _setmode(_fileno(stdout), _O_U16TEXT);
    
    bool silent = false;
    
    // Parse arguments
    for (int i = 1; i < argc; i++) {
        if (wcscmp(argv[i], L"/s") == 0 || wcscmp(argv[i], L"-s") == 0 ||
            wcscmp(argv[i], L"/silent") == 0 || wcscmp(argv[i], L"--silent") == 0) {
            silent = true;
        }
        else if (wcscmp(argv[i], L"/h") == 0 || wcscmp(argv[i], L"-h") == 0 ||
                 wcscmp(argv[i], L"/?") == 0 || wcscmp(argv[i], L"--help") == 0) {
            wprintf(L"Usage: RDPUpdate.exe [options]\n\n");
            wprintf(L"Options:\n");
            wprintf(L"  /s, --silent    Silent mode (no console output)\n");
            wprintf(L"  /h, --help      Show this help\n");
            wprintf(L"\nUpdates rdpwrap.ini to support latest Windows builds.\n");
            return 0;
        }
    }
    
    if (silent) {
        // In silent mode, hide console
        HWND hConsole = GetConsoleWindow();
        if (hConsole) ShowWindow(hConsole, SW_HIDE);
        
        // Redirect output to null
        FILE* nul = NULL;
        _wfopen_s(&nul, L"NUL", L"w");
        if (nul) {
            *stdout = *nul;
        }
    }
    
    bool result = UpdateINI();
    SaveLog();
    
    if (!silent) {
        wprintf(L"\nPress any key to exit...\n");
        _getwch();
    }
    
    return result ? 0 : 1;
}
