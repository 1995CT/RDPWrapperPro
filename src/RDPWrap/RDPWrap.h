#pragma once

// Windows version structure
typedef struct {
    union {
        struct {
            WORD Minor;
            WORD Major;
        } wVersion;
        DWORD dwVersion;
    };
    WORD Release;
    WORD Build;
} FILE_VERSION;

#ifdef _WIN64
typedef unsigned long long PLATFORM_DWORD;
// x64 far jump structure
struct FARJMP {
    BYTE MovOp;         // 48    mov rax, ptr
    BYTE MovRegArg;     // B8
    DWORD64 MovArg;     // PTR
    BYTE PushRaxOp;     // 50    push rax
    BYTE RetOp;         // C3    retn
};
#else
typedef unsigned long PLATFORM_DWORD;
// x86 far jump structure  
struct FARJMP {
    BYTE PushOp;        // 68    push ptr
    DWORD PushArg;      // PTR
    BYTE RetOp;         // C3    retn
};
#endif

// Function pointer types
typedef LONG (WINAPI *SLGETWINDOWSINFORMATIONDWORD)(PWSTR, PDWORD);

// Global variables
extern FARJMP Old_SLGetWindowsInformationDWORD, Stub_SLGetWindowsInformationDWORD;
extern SLGETWINDOWSINFORMATIONDWORD _SLGetWindowsInformationDWORD;
extern INI_FILE *IniFile;
extern wchar_t LogFile[256];
extern HMODULE hTermSrv;

// Functions
bool InitWrapper();
void CloseWrapper();
void LogMessage(const wchar_t* Format, ...);
bool GetModuleVersion(LPCWSTR filePath, FILE_VERSION* pVer);
bool GetSystemVersion(FILE_VERSION* pVer);
PLATFORM_DWORD GetAddressOfData(DWORD pid, const char* data, size_t len);
bool PatchService(int SvcState);
bool UnpatchService();
bool ReadConfig();
bool UpdateINI();
