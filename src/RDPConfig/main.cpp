/*
RDP Wrapper Pro Configuration Tool
Shows status and allows configuration of RDP Wrapper settings
*/

#include <windows.h>
#include <stdio.h>
#include <wchar.h>
#include <commctrl.h>
#include <shlwapi.h>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(linker,"\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

#define APP_NAME L"RDP Wrapper Pro Configuration"
#define APP_VERSION L"2.0.0"

#define ID_LISTENER_STATE 1001
#define ID_SERVICE_STATE 1002
#define ID_RDP_STATE 1003
#define ID_SUPPORT_STATE 1004
#define ID_LISTENING_STATE 1005
#define ID_BUILD_INFO 1006
#define ID_BTN_INSTALL 2001
#define ID_BTN_UNINSTALL 2002
#define ID_BTN_UPDATE 2003
#define ID_BTN_CHECK 2004
#define ID_BTN_DIAG 2005
#define ID_EDIT_LOG 3001

HINSTANCE g_hInst;
HWND g_hWndMain;
HWND g_hStatusListener, g_hStatusService, g_hStatusRDP, g_hStatusSupport, g_hStatusListening, g_hBuildInfo;
HWND g_hBtnInstall, g_hBtnUninstall, g_hBtnUpdate, g_hBtnCheck, g_hBtnDiag;
HWND g_hEditLog;

// Terminal service states
#define TS_STATE_ENABLED 0
#define TS_STATE_DISABLED 1
#define TS_STATE_UNKNOWN 2

struct ServiceStatus {
    bool installed;
    bool running;
    bool listenerRunning;
    int tsState;
    bool fullySupported;
    wchar_t buildInfo[256];
};

void LogMessage(const wchar_t* format, ...)
{
    va_list args;
    va_start(args, format);
    
    wchar_t buffer[1024];
    vswprintf_s(buffer, format, args);
    
    // Append to edit control
    int len = GetWindowTextLengthW(g_hEditLog);
    SendMessageW(g_hEditLog, EM_SETSEL, len, len);
    SendMessageW(g_hEditLog, EM_REPLACESEL, FALSE, (LPARAM)buffer);
    SendMessageW(g_hEditLog, EM_REPLACESEL, FALSE, (LPARAM)L"\r\n");
    
    va_end(args);
}

ServiceStatus GetServiceStatus()
{
    ServiceStatus status = {0};
    status.tsState = TS_STATE_UNKNOWN;
    wcscpy_s(status.buildInfo, L"Unknown");
    
    // Check if service is installed
    SC_HANDLE hSCM = OpenSCManager(NULL, NULL, SC_MANAGER_CONNECT);
    if (hSCM) {
        SC_HANDLE hService = OpenServiceW(hSCM, L"RDPWrapperPro", SERVICE_QUERY_STATUS);
        if (hService) {
            SERVICE_STATUS svcStatus;
            if (QueryServiceStatus(hService, &svcStatus)) {
                status.installed = true;
                status.running = (svcStatus.dwCurrentState == SERVICE_RUNNING);
            }
            CloseServiceHandle(hService);
        }
        CloseServiceHandle(hSCM);
    }
    
    // Check Terminal Services state from registry
    HKEY hKey;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,
        L"SYSTEM\\CurrentControlSet\\Control\\Terminal Server",
        0, KEY_QUERY_VALUE, &hKey) == ERROR_SUCCESS) {
        
        DWORD value = 1;
        DWORD size = sizeof(DWORD);
        if (RegQueryValueExW(hKey, L"fDenyTSConnections", NULL, NULL, (LPBYTE)&value, &size) == ERROR_SUCCESS) {
            status.tsState = (value == 0) ? TS_STATE_ENABLED : TS_STATE_DISABLED;
        }
        RegCloseKey(hKey);
    }
    
    // Get Windows build info
    OSVERSIONINFOEXW osvi;
    ZeroMemory(&osvi, sizeof(OSVERSIONINFOEXW));
    osvi.dwOSVersionInfoSize = sizeof(OSVERSIONINFOEXW);
    
    typedef NTSTATUS (WINAPI *RtlGetVersionPtr)(PRTL_OSVERSIONINFOW);
    HMODULE hNtdll = GetModuleHandleW(L"ntdll.dll");
    if (hNtdll) {
        RtlGetVersionPtr pRtlGetVersion = (RtlGetVersionPtr)GetProcAddress(hNtdll, "RtlGetVersion");
        if (pRtlGetVersion) {
            pRtlGetVersion((PRTL_OSVERSIONINFOW)&osvi);
            swprintf_s(status.buildInfo, L"%d.%d.%d.%d",
                osvi.dwMajorVersion, osvi.dwMinorVersion,
                osvi.dwBuildNumber, osvi.dwBuildNumber);
        }
    }
    
    // Check if RDP is listening
    // Simple check: see if port 3389 is in use
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) == 0) {
        SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (sock != INVALID_SOCKET) {
            sockaddr_in addr;
            addr.sin_family = AF_INET;
            addr.sin_addr.s_addr = inet_addr("127.0.0.1");
            addr.sin_port = htons(3389);
            
            // If we can connect, RDP is listening
            if (connect(sock, (sockaddr*)&addr, sizeof(addr)) == 0) {
                status.listenerRunning = true;
            }
            closesocket(sock);
        }
        WSACleanup();
    }
    
    status.fullySupported = status.installed && status.running && 
                           (status.tsState == TS_STATE_ENABLED) && status.listenerRunning;
    
    return status;
}

void UpdateStatusDisplay()
{
    ServiceStatus status = GetServiceStatus();
    
    // Update status indicators
    SetWindowTextW(g_hStatusService, status.installed ? L"Installed" : L"Not Installed");
    SetWindowTextW(g_hStatusRDP, status.tsState == TS_STATE_ENABLED ? L"Enabled" : 
                   (status.tsState == TS_STATE_DISABLED ? L"Disabled" : L"Unknown"));
    SetWindowTextW(g_hStatusListener, status.listenerRunning ? L"Listening" : L"Not Listening");
    SetWindowTextW(g_hStatusSupport, status.fullySupported ? L"Fully Supported" : L"Not Supported");
    SetWindowTextW(g_hBuildInfo, status.buildInfo);
    
    // Set colors based on status
    COLORREF clrOK = RGB(0, 128, 0);
    COLORREF clrBad = RGB(255, 0, 0);
    COLORREF clrWarn = RGB(255, 128, 0);
    
    // Enable/disable buttons
    EnableWindow(g_hBtnInstall, !status.installed);
    EnableWindow(g_hBtnUninstall, status.installed);
}

void RunCommand(const wchar_t* cmd, const wchar_t* args)
{
    wchar_t command[MAX_PATH * 2];
    swprintf_s(command, L"\"%s\" %s", cmd, args);
    
    LogMessage(L"[CMD] %s", command);
    
    SHELLEXECUTEINFOW sei = {0};
    sei.cbSize = sizeof(sei);
    sei.lpVerb = L"runas";
    sei.lpFile = cmd;
    sei.lpParameters = args;
    sei.nShow = SW_HIDE;
    
    if (ShellExecuteExW(&sei)) {
        LogMessage(L"[OK] Command executed");
    } else {
        LogMessage(L"[ERROR] Failed to execute command (error %d)", GetLastError());
    }
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_CREATE: {
        HFONT hFont = CreateFontW(16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_OUTLINE_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, VARIABLE_PITCH, L"Segoe UI");
        
        int y = 20;
        int labelX = 20;
        int valueX = 180;
        int btnY = 320;
        
        // Title
        CreateWindowW(L"STATIC", APP_NAME,
            WS_VISIBLE | WS_CHILD | SS_CENTER,
            20, y, 560, 30, hWnd, NULL, g_hInst, NULL);
        y += 40;
        
        // Status section
        CreateWindowW(L"STATIC", L"Service:",
            WS_VISIBLE | WS_CHILD | SS_LEFT,
            labelX, y, 150, 20, hWnd, NULL, g_hInst, NULL);
        g_hStatusService = CreateWindowW(L"STATIC", L"Checking...",
            WS_VISIBLE | WS_CHILD | SS_LEFT,
            valueX, y, 200, 20, hWnd, (HMENU)ID_SERVICE_STATE, g_hInst, NULL);
        y += 30;
        
        CreateWindowW(L"STATIC", L"RDP Status:",
            WS_VISIBLE | WS_CHILD | SS_LEFT,
            labelX, y, 150, 20, hWnd, NULL, g_hInst, NULL);
        g_hStatusRDP = CreateWindowW(L"STATIC", L"Checking...",
            WS_VISIBLE | WS_CHILD | SS_LEFT,
            valueX, y, 200, 20, hWnd, (HMENU)ID_RDP_STATE, g_hInst, NULL);
        y += 30;
        
        CreateWindowW(L"STATIC", L"Listener:",
            WS_VISIBLE | WS_CHILD | SS_LEFT,
            labelX, y, 150, 20, hWnd, NULL, g_hInst, NULL);
        g_hStatusListener = CreateWindowW(L"STATIC", L"Checking...",
            WS_VISIBLE | WS_CHILD | SS_LEFT,
            valueX, y, 200, 20, hWnd, (HMENU)ID_LISTENER_STATE, g_hInst, NULL);
        y += 30;
        
        CreateWindowW(L"STATIC", L"Support:",
            WS_VISIBLE | WS_CHILD | SS_LEFT,
            labelX, y, 150, 20, hWnd, NULL, g_hInst, NULL);
        g_hStatusSupport = CreateWindowW(L"STATIC", L"Checking...",
            WS_VISIBLE | WS_CHILD | SS_LEFT,
            valueX, y, 200, 20, hWnd, (HMENU)ID_SUPPORT_STATE, g_hInst, NULL);
        y += 30;
        
        CreateWindowW(L"STATIC", L"Build:",
            WS_VISIBLE | WS_CHILD | SS_LEFT,
            labelX, y, 150, 20, hWnd, NULL, g_hInst, NULL);
        g_hBuildInfo = CreateWindowW(L"STATIC", L"Checking...",
            WS_VISIBLE | WS_CHILD | SS_LEFT,
            valueX, y, 400, 20, hWnd, (HMENU)ID_BUILD_INFO, g_hInst, NULL);
        y += 50;
        
        // Buttons
        g_hBtnInstall = CreateWindowW(L"BUTTON", L"Install",
            WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
            20, btnY, 100, 30, hWnd, (HMENU)ID_BTN_INSTALL, g_hInst, NULL);
        
        g_hBtnUninstall = CreateWindowW(L"BUTTON", L"Uninstall",
            WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
            130, btnY, 100, 30, hWnd, (HMENU)ID_BTN_UNINSTALL, g_hInst, NULL);
        
        g_hBtnUpdate = CreateWindowW(L"BUTTON", L"Update INI",
            WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
            240, btnY, 100, 30, hWnd, (HMENU)ID_BTN_UPDATE, g_hInst, NULL);
        
        g_hBtnCheck = CreateWindowW(L"BUTTON", L"RDP Check",
            WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
            350, btnY, 100, 30, hWnd, (HMENU)ID_BTN_CHECK, g_hInst, NULL);
        
        g_hBtnDiag = CreateWindowW(L"BUTTON", L"Diagnostics",
            WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
            460, btnY, 100, 30, hWnd, (HMENU)ID_BTN_DIAG, g_hInst, NULL);
        
        // Log area
        CreateWindowW(L"STATIC", L"Log:",
            WS_VISIBLE | WS_CHILD | SS_LEFT,
            20, 360, 50, 20, hWnd, NULL, g_hInst, NULL);
        
        g_hEditLog = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_VISIBLE | WS_CHILD | ES_MULTILINE | ES_AUTOVSCROLL | 
            ES_READONLY | WS_VSCROLL | WS_HSCROLL,
            20, 385, 560, 180, hWnd, (HMENU)ID_EDIT_LOG, g_hInst, NULL);
        
        SendMessageW(g_hEditLog, WM_SETFONT, (WPARAM)hFont, TRUE);
        
        // Set timer to update status
        SetTimer(hWnd, 1, 5000, NULL);
        
        LogMessage(L"RDP Wrapper Pro Configuration v%s started", APP_VERSION);
        UpdateStatusDisplay();
        
        return 0;
    }
    
    case WM_TIMER:
        if (wParam == 1) {
            UpdateStatusDisplay();
        }
        return 0;
    
    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case ID_BTN_INSTALL: {
            LogMessage(L"Installing RDP Wrapper Pro...");
            wchar_t installer[MAX_PATH];
            ExpandEnvironmentStringsW(L"%ProgramFiles%\\RDP Wrapper Pro\\RDPWInst.exe", installer, MAX_PATH);
            if (PathFileExistsW(installer)) {
                RunCommand(installer, L"-i");
            } else {
                // Try current directory
                GetModuleFileNameW(NULL, installer, MAX_PATH);
                wchar_t* slash = wcsrchr(installer, L'\\');
                if (slash) {
                    wcscpy_s(slash + 1, MAX_PATH - (slash - installer), L"RDPWInst.exe");
                    RunCommand(installer, L"-i");
                }
            }
            break;
        }
        case ID_BTN_UNINSTALL: {
            LogMessage(L"Uninstalling RDP Wrapper Pro...");
            wchar_t installer[MAX_PATH];
            ExpandEnvironmentStringsW(L"%ProgramFiles%\\RDP Wrapper Pro\\RDPWInst.exe", installer, MAX_PATH);
            RunCommand(installer, L"-u");
            break;
        }
        case ID_BTN_UPDATE: {
            LogMessage(L"Checking for updates...");
            // Run autoupdate script
            wchar_t updater[MAX_PATH];
            ExpandEnvironmentStringsW(L"%ProgramFiles%\\RDP Wrapper Pro\\autoupdate.bat", updater, MAX_PATH);
            if (PathFileExistsW(updater)) {
                RunCommand(updater, L"");
            } else {
                LogMessage(L"[WARN] Auto-updater not found");
            }
            break;
        }
        case ID_BTN_CHECK: {
            LogMessage(L"Starting RDP Check...");
            wchar_t checker[MAX_PATH];
            ExpandEnvironmentStringsW(L"%ProgramFiles%\\RDP Wrapper Pro\\RDPCheck.exe", checker, MAX_PATH);
            if (PathFileExistsW(checker)) {
                ShellExecuteW(NULL, L"open", checker, NULL, NULL, SW_SHOWNORMAL);
            } else {
                LogMessage(L"[WARN] RDPCheck not found");
            }
            break;
        }
        case ID_BTN_DIAG: {
            LogMessage(L"Running diagnostics...");
            LogMessage(L"OS Version: Windows %s", GetServiceStatus().buildInfo);
            LogMessage(L"Service installed: %s", GetServiceStatus().installed ? L"Yes" : L"No");
            LogMessage(L"Service running: %s", GetServiceStatus().running ? L"Yes" : L"No");
            LogMessage(L"RDP enabled: %s", GetServiceStatus().tsState == TS_STATE_ENABLED ? L"Yes" : L"No");
            LogMessage(L"Listener active: %s", GetServiceStatus().listenerRunning ? L"Yes" : L"No");
            break;
        }
        }
        return 0;
    
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hWnd, &ps);
        
        // Draw status indicators with colors
        ServiceStatus status = GetServiceStatus();
        
        // Update colors based on status
        SetBkMode(hdc, TRANSPARENT);
        
        EndPaint(hWnd, &ps);
        return 0;
    }
    
    case WM_DESTROY:
        KillTimer(hWnd, 1);
        PostQuitMessage(0);
        return 0;
    
    default:
        return DefWindowProc(hWnd, message, wParam, lParam);
    }
    return 0;
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow)
{
    g_hInst = hInstance;
    
    // Initialize common controls
    INITCOMMONCONTROLSEX iccex;
    iccex.dwSize = sizeof(iccex);
    iccex.dwICC = ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&iccex);
    
    // Register window class
    WNDCLASSEXW wcex = {0};
    wcex.cbSize = sizeof(wcex);
    wcex.style = CS_HREDRAW | CS_VREDRAW;
    wcex.lpfnWndProc = WndProc;
    wcex.hInstance = hInstance;
    wcex.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wcex.hCursor = LoadCursor(NULL, IDC_ARROW);
    wcex.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wcex.lpszClassName = L"RDPConfigProClass";
    wcex.hIconSm = LoadIcon(NULL, IDI_APPLICATION);
    
    if (!RegisterClassExW(&wcex)) {
        MessageBoxW(NULL, L"Failed to register window class", L"Error", MB_OK | MB_ICONERROR);
        return 1;
    }
    
    // Create main window
    g_hWndMain = CreateWindowExW(
        0,
        L"RDPConfigProClass",
        APP_NAME,
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT,
        620, 620,
        NULL, NULL, hInstance, NULL
    );
    
    if (!g_hWndMain) {
        MessageBoxW(NULL, L"Failed to create window", L"Error", MB_OK | MB_ICONERROR);
        return 1;
    }
    
    ShowWindow(g_hWndMain, nCmdShow);
    UpdateWindow(g_hWndMain);
    
    // Message loop
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    
    return (int)msg.wParam;
}
