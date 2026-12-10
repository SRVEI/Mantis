# Mantis — BrowserMonitor

Copyright © 2026 SRVEI. All rights reserved.

Mantis is a small set of Windows programs that monitor browser window titles on the local computer. When a window title contains one of a configured set of keywords, the program performs an action. The project was created for learning C++ and the Windows API, and as a self-control aid on devices you own.

Before downloading, compiling, installing, or using this software, read this entire document, especially the **Warnings** and **Disclaimer of Liability** sections.

## Table of Contents

1. Overview
2. Project Structure
3. How It Works
4. System Requirements
5. Building
6. Installing and Removing Autostart
7. Configuration
8. Important Warnings
9. Permitted and Prohibited Use
10. Disclaimer of Liability
11. Copyright and License
12. Privacy and Data
13. Reporting Issues

## 1. Overview

The project consists of two programs:

- **BrowserMonitor.exe** is the main program. It runs in the background and checks browser window titles every 500 milliseconds.
- **main.exe** is a small installer that registers BrowserMonitor with Windows Task Scheduler so it starts automatically every time the user logs in.

Supported browsers: Google Chrome, Microsoft Edge, Mozilla Firefox, Brave, Opera, and Vivaldi.

## 2. Project Structure

```text
Mantis/
├── main.cpp                       Autostart installer/uninstaller
├── BrowserMonitor.exe             BrowserMonitor build output
├── README.md                      This document
└── modules/
    ├── BrowserMonitor.cpp         Monitor source code
    ├── BrowserMonitor.manifest    Manifest (requests administrator rights)
    └── BrowserMonitor.rc          Resource script that embeds the manifest
```

## 3. How It Works

1. BrowserMonitor enumerates all visible windows on the desktop.
2. For each window, it checks whether the owning process is one of the supported browsers.
3. The window title is compared against the keyword list. Matching is case-insensitive.
4. If a keyword matches and its cooldown period has elapsed, the program performs an action.
5. Default action: write a `detection.txt` file in the program's folder and open it in Notepad.

The program **only reads window titles**. It does not read page contents, browsing history, cookies, passwords, or keystrokes, and it does not send any data over the network.

## 4. System Requirements

- Windows 10 or Windows 11, 64-bit.
- Administrator rights to install the autostart task.
- To build: MinGW-w64 (for example `x86_64-w64-mingw32-g++` on Linux) or Microsoft Visual C++.

## 5. Building

Example cross-compilation from Linux (for example Fedora) using MinGW-w64:

```bash
# BrowserMonitor (with the administrator manifest)
x86_64-w64-mingw32-windres modules/BrowserMonitor.rc -O coff -o BrowserMonitor.res
x86_64-w64-mingw32-g++ -std=c++17 -O2 -municode -mwindows -static \
    -o BrowserMonitor.exe modules/BrowserMonitor.cpp BrowserMonitor.res

# Autostart installer
x86_64-w64-mingw32-g++ -std=c++17 -O2 -municode -mwindows -static \
    -o main.exe main.cpp -lshell32
```

## 6. Installing and Removing Autostart

### Installing

1. Place `main.exe` and `BrowserMonitor.exe` in the **same folder**, in a permanent location. Task Scheduler stores the full path, so moving the folder breaks autostart.
2. Double-click `main.exe` and approve the UAC prompt.
3. BrowserMonitor starts immediately and will start again automatically about 30 seconds after every login.

Technical details: `main.exe` creates a scheduled task named `BrowserMonitor` with an at-logon trigger, highest privileges (`/RL HIGHEST`), and interactive mode (`/IT`).

### Checking

```bat
schtasks /Query /TN BrowserMonitor
```

### Removing

Run from Command Prompt:

```bat
main.exe uninstall
```

This stops BrowserMonitor and deletes the scheduled task. Alternatively, the task can be deleted manually in the Windows **Task Scheduler** app.

## 7. Configuration

Configuration is done directly in `modules/BrowserMonitor.cpp`, after which the program must be rebuilt:

- `KEYWORDS`: the list of keywords to watch for.
- `COOLDOWN_SECONDS`: minimum delay before the same keyword can trigger the action again (default 10 seconds).
- `MONITOR_INTERVAL_MS`: polling interval (default 500 milliseconds).
- `ExecuteAction()`: the action performed when a keyword is detected.

## 8. Important Warnings

> **WARNING:** This program runs with administrator rights and can start automatically every time the computer is used. Use it only on devices you own or are authorized to manage, and only with the knowledge of every person who uses that device.

- Installing monitoring software on another person's device **without permission** may be illegal. Applicable laws include, but are not limited to, Indonesia's Law No. 11 of 2008 on Electronic Information and Transactions (UU ITE) and its amendments, Law No. 27 of 2022 on Personal Data Protection (UU PDP), and similar laws in other countries.
- Do not modify this program to hide its presence, collect personal data, record activity, or send data to third parties.
- This software is provided as is and has not undergone a security audit. Programs running with administrator rights can affect system stability. Test it first in a safe environment, such as a virtual machine.
- Antivirus software may flag programs that monitor other windows and start automatically. Do not disable security protection on devices you do not own.

## 9. Permitted and Prohibited Use

### Permitted

- Learning C++, the Windows API, and Task Scheduler.
- Self-control on your own device, for example as a reminder to spend less time on social media.
- Supervision of devices you lawfully manage (for example family devices or organization-owned work devices), **with clear notice** to their users and in compliance with applicable laws and policies.

### Prohibited

- Installing the program on another person's device without the permission or knowledge of its owner or users.
- Using the program to spy on, stalk, harass, or intimidate anyone.
- Modifying the program into malware, spyware, stalkerware, or any other harmful software.
- Using the program for any activity that violates the law, privacy rights, or third-party terms of service.

## 10. Disclaimer of Liability

THIS SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE, AND NONINFRINGEMENT.

By downloading, compiling, installing, modifying, or using this software, you acknowledge that:

1. You have read, understood, and agree to the entire contents of this document.
2. You are solely and fully responsible for how you use this software, including compliance with all laws and regulations that apply in your jurisdiction.
3. The developer is **not responsible** for any misuse of this software, whether in its original form or after modification by others.
4. In no event shall the developer or copyright holder be liable for any claim, damages, data loss, system disruption, financial loss, legal action, or other liability, whether in an action of contract, tort, or otherwise, arising from, out of, or in connection with this software or its use.
5. All consequences of use that violates the law, infringes on the privacy of others, or contradicts this document are the sole responsibility of the user.

This disclaimer applies to the fullest extent permitted by applicable law. If any part of this disclaimer is held unenforceable, the remaining parts remain in effect.

## 11. Copyright and License

Copyright © 2026 SRVEI. All rights reserved.

All source code, build outputs, and documentation in this repository are protected by copyright. This repository currently does **not** include an open-source license. This means:

- You may view the source code and fork it on GitHub as permitted by the GitHub Terms of Service.
- You may not copy, redistribute, sell, or republish this software, in whole or in part, without written permission from the copyright holder.
- Personal use for learning purposes is permitted, subject to the Warnings and Disclaimer of Liability sections above.

Third-party product names and trademarks mentioned in this document (Windows, Chrome, Edge, Firefox, Brave, Opera, Vivaldi, YouTube, Facebook, Instagram) belong to their respective owners. They are mentioned for identification only and do not imply affiliation or endorsement.

## 12. Privacy and Data

In its original form, BrowserMonitor:

- does not send any data over the internet;
- does not keep a history of window titles;
- writes only one file, `detection.txt`, containing the most recently detected keyword, and overwrites it on every new detection.

If you modify the program so that it collects or stores data, you are responsible for complying with applicable personal data protection regulations.

## 13. Reporting Issues

Report bugs or questions through the repository's **Issues** page on GitHub: <https://github.com/SRVEI/Mantis/issues>.

If you find this software being misused or installed on your device without permission, delete the `BrowserMonitor` scheduled task in Task Scheduler and then delete the program files.

---

Copyright © 2026 SRVEI. All rights reserved.
