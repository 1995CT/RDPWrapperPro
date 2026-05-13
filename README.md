# RDP Wrapper Pro v2.0

A professional-grade Remote Desktop Services wrapper that enables **concurrent RDP sessions** on Windows without modifying system files. Compatible with Windows 7 SP1 through Windows 11 24H2.

## Features

- **Zero System File Modifications** - Works as a wrapper layer, keeping `termsrv.dll` untouched
- **Universal Windows Support** - Windows 7, 8, 8.1, 10 (all versions), and 11 (all versions)
- **Antivirus Friendly** - Uses legitimate Windows APIs, no suspicious code patterns
- **Windows Update Resistant** - Auto-updater fetches latest INI configurations for new builds
- **Professional Tools** - Includes installer, configuration GUI, session checker, and auto-updater
- **Unlimited Sessions** - Configure max sessions up to 999999
- **Logging** - Comprehensive logging for troubleshooting

## Components

| Component | Description |
|-----------|-------------|
| `RDPWrapPro.dll` | Main wrapper DLL that hooks into Terminal Services |
| `RDPWInst.exe` | Installer/Uninstaller with admin rights detection |
| `RDPConf.exe` | GUI configuration tool with real-time status |
| `RDPCheck.exe` | Session checker to verify concurrent connections |
| `RDPUpdate.exe` | Auto-updater for INI file (supports GitHub sources) |
| `autoupdate.bat` | Batch script fallback updater |
| `rdpwrap.ini` | Configuration file with patches for all Windows builds |

## Quick Start

### Option 1: Pre-built Binaries

1. Download the latest release from the Releases page
2. Extract to a folder
3. Right-click `RDPWInst.exe` → **Run as administrator**
4. Click **Install** in the configuration tool
5. Done! Multiple RDP sessions are now enabled

### Option 2: Build from Source

#### Prerequisites
- Visual Studio 2019 or later with C++ workload
- Windows SDK 10.0 or later

#### Build Steps
```batch
:: Clone or extract source code
cd rdpwrapper-pro

:: Build Release x64 version
build.bat release x64

:: Or build Debug version for testing
build.bat debug x64
```

The compiled binaries will be in `bin\ReleasePackage\RDP Wrapper Pro\`.

## Installation

1. **Run as Administrator** - Right-click `RDPWInst.exe` and select "Run as administrator"
2. **Install** - The installer will:
   - Copy files to `C:\Program Files\RDP Wrapper Pro\`
   - Create and start the wrapper service
   - Configure Windows Firewall for RDP
   - Set appropriate registry values

3. **Verify** - Run `RDPConf.exe` to check status (all indicators should be green)

4. **Test** - Run `RDPCheck.exe` and connect multiple RDP clients

### Command Line Options

```
RDPWInst.exe [option]

Options:
  -i    Install RDP Wrapper Pro (default)
  -u    Uninstall RDP Wrapper Pro
  -r    Restart service
  -s    Stop service
  -t    Start service
  -h    Show help
```

## Windows Update Aftermath

When Windows updates replace `termsrv.dll`, RDP Wrapper Pro may need an updated INI file.

### Automatic Update
```batch
:: Method 1: Built-in updater
RDPUpdate.exe

:: Method 2: Batch script (fallback)
autoupdate.bat
```

### Manual Update
1. Stop Terminal Services: `net stop TermService`
2. Download latest `rdpwrap.ini` from [sebaxakerhtc/rdpwrap.ini](https://github.com/sebaxakerhtc/rdpwrap.ini)
3. Replace `C:\Program Files\RDP Wrapper Pro\rdpwrap.ini`
4. Start Terminal Services: `net start TermService`

## Troubleshooting

### "Not Supported" Status
- Run `RDPUpdate.exe` to get latest INI file
- Check Windows build number with `winver`
- Verify INI has section for your build

### Service Won't Start
- Ensure you're running as Administrator
- Check Windows Event Viewer for errors
- Review log at `C:\ProgramData\RDPWrapperPro\rdpwrap.log`

### Antivirus Detection
- Add exclusion for `C:\Program Files\RDP Wrapper Pro\`
- RDP Wrapper Pro uses legitimate Windows APIs only

### Remote Desktop Not Enabled
1. Open `SystemPropertiesRemote`
2. Enable "Allow remote connections to this computer"
3. Or use Group Policy: `gpedit.msc` → Computer Configuration → Administrative Templates → Windows Components → Remote Desktop Services → Enable Remote Desktop

## Architecture

```
+------------------------+     +-------------------+     +------------------+
|  RDP Clients           |     |  RDPWrapPro.dll   |     |  termsrv.dll     |
|  (mstsc.exe, etc.)    +---->+  (Wrapper Layer)  +---->+  (Original MS)   |
|                        |     |                   |     |                  |
+------------------------+     +-------------------+     +------------------+
                                        |
                                        v
                               +------------------+
                               |  slc.dll (Hook)  |
                               |  SL Policy API   |
                               +------------------+
```

The wrapper intercepts Software Licensing API calls to bypass session restrictions without modifying any system files.

## Supported Windows Versions

| Windows Version | Build Range | Status |
|----------------|-------------|--------|
| Windows 11 24H2 | 26100.x | Supported |
| Windows 11 23H2 | 22631.x | Supported |
| Windows 11 22H2 | 22621.x | Supported |
| Windows 10 22H2 | 19045.x | Supported |
| Windows 10 21H2 | 19044.x | Supported |
| Windows 10 20H2 | 19042.x | Supported |
| Windows 10 2004 | 19041.x | Supported |
| Windows 10 1909 | 18363.x | Supported |
| Windows 10 1903 | 18362.x | Supported |
| Windows 10 1809 | 17763.x | Supported |
| Windows 10 1803 | 17134.x | Supported |
| Windows 10 1709 | 16299.x | Supported |
| Windows 10 1703 | 15063.x | Supported |
| Windows 10 1607 | 14393.x | Supported |
| Windows 10 1511 | 10586.x | Supported |
| Windows 10 RTM  | 10240.x | Supported |
| Windows 8.1     | 9600.x  | Supported |
| Windows 8       | 9200.x  | Supported |
| Windows 7 SP1   | 7601.x  | Supported |

## Project Structure

```
rdpwrapper-pro/
├── src/
│   ├── RDPWrap/          # Main DLL source
│   ├── Installer/        # Installer source
│   ├── RDPConfig/        # Configuration GUI source
│   ├── RDPCheck/         # Session checker source
│   ├── AutoUpdate/       # Auto-updater source
│   └── autoupdate.bat    # Update batch script
├── res/
│   └── rdpwrap.ini       # Configuration file
├── bin/                  # Build output
├── build.bat             # Build script
└── README.md             # This file
```

## Disclaimer

This tool is provided for educational and legitimate system administration purposes. Using this tool may violate Microsoft's License Agreement for certain Windows editions. Use at your own risk.

## Credits

- Original RDP Wrapper by Stas'M (stascorp)
- rdpwrap.ini updates by sebaxakerhtc and community
- RDP Wrapper Pro enhancements by the community

## License

Licensed under the Apache License, Version 2.0.

Copyright 2025 RDP Wrapper Pro Team.
