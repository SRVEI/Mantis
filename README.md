# Mantis

Copyright © 2026 SRVEI. All rights reserved.

Mantis is a Windows utility written in C++ that checks visible browser window titles for configured keywords. It is intended for learning the Windows API and personal self-control on devices you own or are authorized to manage.

> **Important:** The program requests administrator privileges and can run automatically at login. Use it only with the device owner's authorization and with clear notice to its users. Do not use or modify it for covert monitoring, data collection, or other harmful activity. The software is provided as-is and has not undergone a security audit.

## Project structure

```text
Mantis/
├── src/
│   ├── main.cpp
│   └── BrowserMonitor.cpp
├── resources/
│   ├── BrowserMonitor.manifest
│   └── BrowserMonitor.rc
├── BrowserMonitor.exe
└── README.md
```

- `src/main.cpp`: installer and uninstaller for the Windows scheduled task.
- `src/BrowserMonitor.cpp`: browser-window detection, keyword matching, cooldown, and action handling.
- `resources/`: application manifest and Windows resource script.
- `BrowserMonitor.exe`: prebuilt monitor executable.

## How it works

1. Enumerates visible desktop windows and identifies supported browsers (Chrome, Edge, Firefox, Brave, Opera, and Vivaldi).
2. Checks window titles against the configured keywords, without case sensitivity.
3. Applies a per-keyword cooldown (10 seconds by default).
4. Writes the latest detected keyword to `detection.txt` beside the executable and opens it in Notepad.

The program reads window titles only. It does not read page contents, browsing history, cookies, passwords, or keystrokes, and it does not transmit data over the network.

## Requirements

- Windows 10 or Windows 11 (64-bit).
- MinGW-w64 for cross-compilation, or Microsoft Visual C++.

## Build (MinGW-w64)

Run these commands from the repository root:

```bash
# Build the monitor and embed its administrator manifest.
x86_64-w64-mingw32-windres resources/BrowserMonitor.rc -O coff -o BrowserMonitor.res
x86_64-w64-mingw32-g++ -std=c++17 -O2 -municode -mwindows -static \
    -o BrowserMonitor.exe src/BrowserMonitor.cpp BrowserMonitor.res

# Build the autostart installer.
x86_64-w64-mingw32-g++ -std=c++17 -O2 -municode -mwindows -static \
    -o main.exe src/main.cpp -lshell32
```

Keep `main.exe` and `BrowserMonitor.exe` in the same permanent folder when installing. Run `main.exe` and approve the UAC prompt to register the scheduled task. To remove it, run:

```bat
main.exe uninstall
```

## Configuration

Edit `src/BrowserMonitor.cpp` and rebuild:

- `KEYWORDS`: phrases checked in browser window titles.
- `COOLDOWN_SECONDS`: minimum time between repeated triggers for a keyword.
- `MONITOR_INTERVAL_MS`: polling interval (500 ms by default).
- `ExecuteAction()`: action performed after a match.

## Privacy, permitted use, and legal notice

Use this software only on devices you own or are lawfully authorized to manage, and make sure every user is informed. Installing monitoring software without permission may violate privacy laws, including applicable Indonesian electronic information and personal data protection laws. Do not use it to spy on, stalk, harass, or intimidate anyone, and do not turn it into malware, spyware, or covert monitoring software.

In its original form, Mantis stores no browsing history and sends no data over the internet. It overwrites a single `detection.txt` file with the latest detected keyword.

## Disclaimer

THIS SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND. The developer and copyright holder are not liable for misuse, data loss, system disruption, legal claims, or other damages arising from use of this software, to the fullest extent permitted by applicable law. You are solely responsible for lawful use and compliance with applicable rules.

## Copyright and license

Copyright © 2026 SRVEI. All rights reserved. This repository does not currently include an open-source license. Copying, redistributing, selling, or republishing the software, in whole or in part, requires prior written permission from the copyright holder. Personal learning use is permitted subject to this notice.

Report bugs through [GitHub Issues](https://github.com/SRVEI/Mantis/issues).
