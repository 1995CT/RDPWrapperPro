/*
Copyright 2025 RDP Wrapper Pro Team.
Licensed under the Apache License, Version 2.0
*/

#include "stdafx.h"
#include "IniFile.h"

static INI_SECTION* GetSection(INI_FILE* IniFile, const wchar_t* SectionName) {
    if (!IniFile || !SectionName) return NULL;
    
    for (int i = 0; i < IniFile->SectionCount; i++) {
        if (_wcsicmp(IniFile->Sections[i].Name, SectionName) == 0) {
            return &IniFile->Sections[i];
        }
    }
    return NULL;
}

static INI_SECTION* AddSection(INI_FILE* IniFile, const wchar_t* SectionName) {
    if (!IniFile || !SectionName) return NULL;
    if (IniFile->SectionCount >= INI_MAX_SECTIONS) return NULL;
    
    INI_SECTION* section = GetSection(IniFile, SectionName);
    if (section) return section;
    
    section = &IniFile->Sections[IniFile->SectionCount++];
    wcsncpy(section->Name, SectionName, 255);
    section->Name[255] = L'\0';
    section->KeyCount = 0;
    return section;
}

static INI_KEY* GetKey(INI_SECTION* Section, const wchar_t* KeyName) {
    if (!Section || !KeyName) return NULL;
    
    for (int i = 0; i < Section->KeyCount; i++) {
        if (_wcsicmp(Section->Keys[i].Name, KeyName) == 0) {
            return &Section->Keys[i];
        }
    }
    return NULL;
}

static INI_KEY* AddKey(INI_SECTION* Section, const wchar_t* KeyName) {
    if (!Section || !KeyName) return NULL;
    if (Section->KeyCount >= INI_MAX_KEYS) return NULL;
    
    INI_KEY* key = GetKey(Section, KeyName);
    if (key) return key;
    
    key = &Section->Keys[Section->KeyCount++];
    wcsncpy(key->Name, KeyName, 255);
    key->Name[255] = L'\0';
    key->Value[0] = L'\0';
    return key;
}

INI_FILE* IniOpen(const wchar_t* FilePath) {
    if (!FilePath) return NULL;
    
    INI_FILE* iniFile = (INI_FILE*)calloc(1, sizeof(INI_FILE));
    if (!iniFile) return NULL;
    
    wcsncpy(iniFile->FilePath, FilePath, MAX_PATH - 1);
    iniFile->FilePath[MAX_PATH - 1] = L'\0';
    iniFile->SectionCount = 0;
    
    FILE* file = NULL;
    _wfopen_s(&file, FilePath, L"r, ccs=UTF-16LE");
    if (!file) {
        // File doesn't exist, create with default section
        AddSection(iniFile, L"Main");
        return iniFile;
    }
    
    INI_SECTION* currentSection = NULL;
    wchar_t line[INI_MAX_LINE];
    
    while (fgetws(line, INI_MAX_LINE, file)) {
        // Remove newline characters
        size_t len = wcslen(line);
        while (len > 0 && (line[len-1] == L'\n' || line[len-1] == L'\r')) {
            line[--len] = L'\0';
        }
        
        // Skip empty lines and comments
        if (len == 0 || line[0] == L';' || line[0] == L'#') continue;
        
        // Parse section [SectionName]
        if (line[0] == L'[' && line[len-1] == L']') {
            line[len-1] = L'\0';
            currentSection = AddSection(iniFile, line + 1);
            continue;
        }
        
        // Parse key=value
        if (currentSection) {
            wchar_t* equals = wcschr(line, L'=');
            if (equals) {
                *equals = L'\0';
                wchar_t* keyName = line;
                wchar_t* keyValue = equals + 1;
                
                // Trim key
                while (*keyName == L' ' || *keyName == L'\t') keyName++;
                size_t keyLen = wcslen(keyName);
                while (keyLen > 0 && (keyName[keyLen-1] == L' ' || keyName[keyLen-1] == L'\t')) {
                    keyName[--keyLen] = L'\0';
                }
                
                // Trim value
                while (*keyValue == L' ' || *keyValue == L'\t') keyValue++;
                
                INI_KEY* key = AddKey(currentSection, keyName);
                if (key) {
                    wcsncpy(key->Value, keyValue, INI_MAX_VALUE - 1);
                    key->Value[INI_MAX_VALUE - 1] = L'\0';
                }
            }
        }
    }
    
    fclose(file);
    return iniFile;
}

void IniClose(INI_FILE* IniFile) {
    if (IniFile) {
        free(IniFile);
    }
}

const wchar_t* IniReadString(INI_FILE* IniFile, const wchar_t* Section, const wchar_t* Key, const wchar_t* Default) {
    if (!IniFile || !Section || !Key) return Default;
    
    INI_SECTION* section = GetSection(IniFile, Section);
    if (!section) return Default;
    
    INI_KEY* key = GetKey(section, Key);
    if (!key) return Default;
    
    return key->Value;
}

int IniReadInt(INI_FILE* IniFile, const wchar_t* Section, const wchar_t* Key, int Default) {
    const wchar_t* value = IniReadString(IniFile, Section, Key, NULL);
    if (!value || !value[0]) return Default;
    return _wtoi(value);
}

bool IniWriteString(INI_FILE* IniFile, const wchar_t* Section, const wchar_t* Key, const wchar_t* Value) {
    if (!IniFile || !Section || !Key) return false;
    
    INI_SECTION* section = AddSection(IniFile, Section);
    if (!section) return false;
    
    INI_KEY* key = AddKey(section, Key);
    if (!key) return false;
    
    wcsncpy(key->Value, Value ? Value : L"", INI_MAX_VALUE - 1);
    key->Value[INI_MAX_VALUE - 1] = L'\0';
    
    return true;
}

bool IniWriteInt(INI_FILE* IniFile, const wchar_t* Section, const wchar_t* Key, int Value) {
    wchar_t buffer[32];
    _itow_s(Value, buffer, 10);
    return IniWriteString(IniFile, Section, Key, buffer);
}

bool IniSave(INI_FILE* IniFile) {
    if (!IniFile) return false;
    
    FILE* file = NULL;
    _wfopen_s(&file, IniFile->FilePath, L"w, ccs=UTF-16LE");
    if (!file) return false;
    
    for (int i = 0; i < IniFile->SectionCount; i++) {
        INI_SECTION* section = &IniFile->Sections[i];
        fwprintf(file, L"[%s]\n", section->Name);
        
        for (int j = 0; j < section->KeyCount; j++) {
            INI_KEY* key = &section->Keys[j];
            fwprintf(file, L"%s=%s\n", key->Name, key->Value);
        }
        
        fwprintf(file, L"\n");
    }
    
    fclose(file);
    return true;
}
