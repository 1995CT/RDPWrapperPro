#pragma once

#define INI_MAX_SECTIONS 256
#define INI_MAX_KEYS 64
#define INI_MAX_VALUE 4096
#define INI_MAX_LINE 8192

typedef struct _INI_KEY {
    wchar_t Name[256];
    wchar_t Value[INI_MAX_VALUE];
} INI_KEY;

typedef struct _INI_SECTION {
    wchar_t Name[256];
    INI_KEY Keys[INI_MAX_KEYS];
    int KeyCount;
} INI_SECTION;

typedef struct _INI_FILE {
    INI_SECTION Sections[INI_MAX_SECTIONS];
    int SectionCount;
    wchar_t FilePath[MAX_PATH];
} INI_FILE;

INI_FILE* IniOpen(const wchar_t* FilePath);
void IniClose(INI_FILE* IniFile);
const wchar_t* IniReadString(INI_FILE* IniFile, const wchar_t* Section, const wchar_t* Key, const wchar_t* Default);
int IniReadInt(INI_FILE* IniFile, const wchar_t* Section, const wchar_t* Key, int Default);
bool IniWriteString(INI_FILE* IniFile, const wchar_t* Section, const wchar_t* Key, const wchar_t* Value);
bool IniWriteInt(INI_FILE* IniFile, const wchar_t* Section, const wchar_t* Key, int Value);
bool IniSave(INI_FILE* IniFile);
