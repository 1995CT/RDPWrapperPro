/*
RDP Wrapper Pro - RDP Connection Check Utility
Tests if multiple concurrent RDP sessions are working
*/

#include <windows.h>
#include <wtsapi32.h>
#include <stdio.h>
#include <wchar.h>

#pragma comment(lib, "wtsapi32.lib")
#pragma comment(lib, "user32.lib")

#define APP_NAME L"RDP Wrapper Pro - Session Checker"

void LogMessage(HWND hEdit, const wchar_t* format, ...)
{
    va_list args;
    va_start(args, format);
    
    wchar_t buffer[1024];
    vswprintf_s(buffer, format, args);
    
    int len = GetWindowTextLengthW(hEdit);
    SendMessageW(hEdit, EM_SETSEL, len, len);
    SendMessageW(hEdit, EM_REPLACESEL, FALSE, (LPARAM)buffer);
    SendMessageW(hEdit, EM_REPLACESEL, FALSE, (LPARAM)L"\r\n");
    
    va_end(args);
}

int GetActiveSessions()
{
    int count = 0;
    PWTS_SESSION_INFO pSessions = NULL;
    DWORD sessionCount = 0;
    
    if (WTSEnumerateSessions(WTS_CURRENT_SERVER_HANDLE, 0, 1, &pSessions, &sessionCount)) {
        for (DWORD i = 0; i < sessionCount; i++) {
            if (pSessions[i].State == WTSActive || pSessions[i].State == WTSConnected) {
                count++;
            }
        }
        WTSFreeMemory(pSessions);
    }
    
    return count;
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    static HWND hEditLog;
    
    switch (message) {
    case WM_CREATE: {
        CreateWindowW(L"STATIC", L"RDP Session Checker",
            WS_VISIBLE | WS_CHILD | SS_CENTER,
            20, 10, 440, 25, hWnd, NULL, NULL, NULL);
        
        CreateWindowW(L"STATIC", L"This tool checks if RDP Wrapper Pro is working correctly.",
            WS_VISIBLE | WS_CHILD | SS_LEFT,
            20, 40, 440, 20, hWnd, NULL, NULL, NULL);
        
        CreateWindowW(L"BUTTON", L"Check Sessions",
            WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
            20, 70, 120, 30, hWnd, (HMENU)1, NULL, NULL);
        
        CreateWindowW(L"BUTTON", L"Start RDP Client",
            WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
            150, 70, 120, 30, hWnd, (HMENU)2, NULL, NULL);
        
        hEditLog = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_VISIBLE | WS_CHILD | ES_MULTILINE | ES_AUTOVSCROLL | 
            ES_READONLY | WS_VSCROLL,
            20, 110, 440, 230, hWnd, NULL, NULL, NULL);
        
        LogMessage(hEditLog, L"RDP Checker started.");
        LogMessage(hEditLog, L"Click 'Check Sessions' to see current RDP sessions.");
        
        return 0;
    }
    
    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case 1: {
            LogMessage(hEditLog, L"\n--- Checking RDP Sessions ---");
            
            // Check if Terminal Services is running
            SC_HANDLE hSCM = OpenSCManager(NULL, NULL, SC_MANAGER_CONNECT);
            if (hSCM) {
                SC_HANDLE hService = OpenServiceW(hSCM, L"TermService", SERVICE_QUERY_STATUS);
                if (hService) {
                    SERVICE_STATUS status;
                    if (QueryServiceStatus(hService, &status)) {
                        LogMessage(hEditLog, L"Terminal Services: %s",
                            status.dwCurrentState == SERVICE_RUNNING ? L"Running" : L"Not Running");
                    }
                    CloseServiceHandle(hService);
                } else {
                    LogMessage(hEditLog, L"Terminal Services: Cannot query status");
                }
                CloseServiceHandle(hSCM);
            }
            
            // Enumerate sessions
            PWTS_SESSION_INFO pSessions = NULL;
            DWORD sessionCount = 0;
            
            if (WTSEnumerateSessions(WTS_CURRENT_SERVER_HANDLE, 0, 1, &pSessions, &sessionCount)) {
                LogMessage(hEditLog, L"Total sessions found: %d", sessionCount);
                
                int activeCount = 0;
                for (DWORD i = 0; i < sessionCount; i++) {
                    wchar_t* stateStr = L"Unknown";
                    switch (pSessions[i].State) {
                    case WTSActive: stateStr = L"Active"; activeCount++; break;
                    case WTSConnected: stateStr = L"Connected"; activeCount++; break;
                    case WTSDisconnected: stateStr = L"Disconnected"; break;
                    case WTSListen: stateStr = L"Listening"; break;
                    case WTSReset: stateStr = L"Reset"; break;
                    case WTSDown: stateStr = L"Down"; break;
                    case WTSInit: stateStr = L"Initializing"; break;
                    }
                    
                    // Get username
                    wchar_t* username = NULL;
                    DWORD bytesReturned = 0;
                    WTSQuerySessionInformation(WTS_CURRENT_SERVER_HANDLE, pSessions[i].SessionId, 
                        WTSUserName, &username, &bytesReturned);
                    
                    LogMessage(hEditLog, L"  Session %d (ID: %d): %s - %s",
                        i + 1, pSessions[i].SessionId, 
                        username ? username : L"(no user)", stateStr);
                    
                    if (username) WTSFreeMemory(username);
                }
                
                WTSFreeMemory(pSessions);
                
                LogMessage(hEditLog, L"\nActive/Connected sessions: %d", activeCount);
                
                if (activeCount > 1) {
                    LogMessage(hEditLog, L"SUCCESS: Multiple concurrent sessions detected!");
                    LogMessage(hEditLog, L"RDP Wrapper Pro is working correctly.");
                } else if (activeCount == 1) {
                    LogMessage(hEditLog, L"INFO: Only 1 active session found.");
                    LogMessage(hEditLog, L"Try connecting another RDP client to test.");
                } else {
                    LogMessage(hEditLog, L"INFO: No active sessions found.");
                }
            } else {
                LogMessage(hEditLog, L"ERROR: Cannot enumerate sessions (error %d)", GetLastError());
            }
            break;
        }
        case 2: {
            // Launch mstsc.exe
            LogMessage(hEditLog, L"\nStarting Remote Desktop client (mstsc.exe)...");
            ShellExecuteW(NULL, L"open", L"mstsc.exe", NULL, NULL, SW_SHOWNORMAL);
            break;
        }
        }
        return 0;
    
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    
    default:
        return DefWindowProc(hWnd, message, wParam, lParam);
    }
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow)
{
    WNDCLASSEXW wcex = {0};
    wcex.cbSize = sizeof(wcex);
    wcex.style = CS_HREDRAW | CS_VREDRAW;
    wcex.lpfnWndProc = WndProc;
    wcex.hInstance = hInstance;
    wcex.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wcex.hCursor = LoadCursor(NULL, IDC_ARROW);
    wcex.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wcex.lpszClassName = L"RDPCheckProClass";
    wcex.hIconSm = LoadIcon(NULL, IDI_APPLICATION);
    
    if (!RegisterClassExW(&wcex)) {
        MessageBoxW(NULL, L"Failed to register window class", L"Error", MB_OK | MB_ICONERROR);
        return 1;
    }
    
    HWND hWnd = CreateWindowExW(
        0,
        L"RDPCheckProClass",
        APP_NAME,
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT,
        500, 400,
        NULL, NULL, hInstance, NULL
    );
    
    if (!hWnd) {
        MessageBoxW(NULL, L"Failed to create window", L"Error", MB_OK | MB_ICONERROR);
        return 1;
    }
    
    ShowWindow(hWnd, nCmdShow);
    UpdateWindow(hWnd);
    
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    
    return (int)msg.wParam;
}
