// main.cpp - Installer autostart untuk BrowserMonitor.exe
//
// Cara pakai (letakkan main.exe satu folder dengan BrowserMonitor.exe):
//   main.exe            -> daftarkan BrowserMonitor agar jalan setiap login, lalu jalankan sekarang
//   main.exe uninstall  -> hentikan dan hapus autostart
//
// BrowserMonitor butuh hak administrator (requireAdministrator), sehingga
// registry Run tidak bisa dipakai (Windows melewatkan program yang butuh
// elevasi di sana). Solusinya Task Scheduler dengan /RL HIGHEST: berjalan
// otomatis dengan hak admin saat login, tanpa prompt UAC.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>

#include <string>
#include <vector>

namespace {

const wchar_t* TASK_NAME = L"BrowserMonitor";
const wchar_t* MONITOR_EXE = L"BrowserMonitor.exe";
const wchar_t* APP_TITLE = L"BrowserMonitor Setup";

std::wstring ExeDirectory() {
    wchar_t path[MAX_PATH]{};
    const DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) return L"";

    std::wstring dir(path, length);
    const size_t separator = dir.find_last_of(L"\\/");
    if (separator == std::wstring::npos) return L"";
    dir.resize(separator + 1);
    return dir;
}

bool IsElevated() {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
        return false;

    TOKEN_ELEVATION elevation{};
    DWORD size = 0;
    const bool ok = GetTokenInformation(
        token, TokenElevation, &elevation, sizeof(elevation), &size
    ) != FALSE;
    CloseHandle(token);
    return ok && elevation.TokenIsElevated != 0;
}

// Relaunch with administrator rights and propagate the elevated process exit code.
bool RelaunchElevated(const std::wstring& arguments, DWORD& exitCode) {
    wchar_t self[MAX_PATH]{};
    const DWORD length = GetModuleFileNameW(nullptr, self, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) return false;

    SHELLEXECUTEINFOW info{};
    info.cbSize = sizeof(info);
    info.fMask = SEE_MASK_NOCLOSEPROCESS;
    info.lpVerb = L"runas";
    info.lpFile = self;
    info.lpParameters = arguments.empty() ? nullptr : arguments.c_str();
    info.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&info)) return false;
    if (!info.hProcess) return false;

    const DWORD waitResult = WaitForSingleObject(info.hProcess, INFINITE);
    if (waitResult != WAIT_OBJECT_0) {
        const DWORD error = waitResult == WAIT_FAILED ? GetLastError() : ERROR_GEN_FAILURE;
        CloseHandle(info.hProcess);
        SetLastError(error);
        return false;
    }

    const BOOL gotExitCode = GetExitCodeProcess(info.hProcess, &exitCode);
    const DWORD error = gotExitCode ? ERROR_SUCCESS : GetLastError();
    CloseHandle(info.hProcess);
    if (!gotExitCode) SetLastError(error);
    return gotExitCode != FALSE;
}

// Jalankan schtasks.exe tanpa jendela dan kembalikan exit code-nya.
DWORD RunSchtasks(const std::wstring& arguments) {
    std::vector<wchar_t> systemDirectory(MAX_PATH);
    const UINT length = GetSystemDirectoryW(
        systemDirectory.data(), static_cast<UINT>(systemDirectory.size()));
    if (length == 0) {
        const DWORD error = GetLastError();
        return error == ERROR_SUCCESS ? ERROR_PATH_NOT_FOUND : error;
    }
    if (length >= systemDirectory.size()) return ERROR_INSUFFICIENT_BUFFER;

    std::wstring executable(systemDirectory.data(), length);
    executable += L"\\schtasks.exe";

    const std::wstring commandLine = L"\"" + executable + L"\" " + arguments;
    std::vector<wchar_t> buffer(commandLine.begin(), commandLine.end());
    buffer.push_back(L'\0');

    STARTUPINFOW startupInfo{};
    startupInfo.cb = sizeof(startupInfo);
    PROCESS_INFORMATION processInfo{};

    if (!CreateProcessW(executable.c_str(), buffer.data(), nullptr, nullptr, FALSE,
                        CREATE_NO_WINDOW, nullptr, nullptr,
                        &startupInfo, &processInfo))
        return GetLastError();

    const DWORD waitResult = WaitForSingleObject(processInfo.hProcess, INFINITE);
    DWORD exitCode = 1;
    if (waitResult == WAIT_OBJECT_0) {
        if (!GetExitCodeProcess(processInfo.hProcess, &exitCode)) {
            exitCode = GetLastError();
            if (exitCode == ERROR_SUCCESS) exitCode = 1;
        }
    } else {
        exitCode = GetLastError();
        if (exitCode == ERROR_SUCCESS) exitCode = 1;
    }

    CloseHandle(processInfo.hThread);
    CloseHandle(processInfo.hProcess);
    return exitCode;
}

int Install() {
    const std::wstring executableDirectory = ExeDirectory();
    if (executableDirectory.empty()) {
        MessageBoxW(nullptr,
            L"Tidak dapat menentukan folder instalasi.",
            APP_TITLE, MB_ICONERROR);
        return 1;
    }

    const std::wstring monitorPath = executableDirectory + MONITOR_EXE;
    const DWORD monitorAttributes = GetFileAttributesW(monitorPath.c_str());
    if (monitorAttributes == INVALID_FILE_ATTRIBUTES ||
        (monitorAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        MessageBoxW(nullptr,
            (L"File tidak ditemukan:\n" + monitorPath +
             L"\n\nLetakkan main.exe satu folder dengan BrowserMonitor.exe.").c_str(),
            APP_TITLE, MB_ICONERROR);
        return 1;
    }

    // /SC ONLOGON : jalan setiap user login (setelah laptop menyala)
    // /RL HIGHEST : jalan dengan hak admin tanpa prompt UAC
    // /IT         : hanya saat user login interaktif (butuh akses ke jendela desktop)
    // /DELAY      : tunggu 30 detik agar desktop siap
    // /F          : timpa task lama bila sudah ada
    const std::wstring createArgs =
        std::wstring(L"/Create /F /TN \"") + TASK_NAME + L"\""
        L" /TR \"\\\"" + monitorPath + L"\\\"\""
        L" /SC ONLOGON /RL HIGHEST /IT /DELAY 0000:30";

    const DWORD result = RunSchtasks(createArgs);
    if (result != 0) {
        MessageBoxW(nullptr,
            (L"Gagal membuat scheduled task (kode " +
             std::to_wstring(result) + L").").c_str(),
            APP_TITLE, MB_ICONERROR);
        return 1;
    }

    // Jalankan sekarang juga, tanpa perlu restart.
    const DWORD runResult =
        RunSchtasks(std::wstring(L"/Run /TN \"") + TASK_NAME + L"\"");
    if (runResult != 0) {
        MessageBoxW(nullptr,
            (L"Scheduled task berhasil dibuat, tetapi BrowserMonitor "
             L"gagal dijalankan sekarang (kode " +
             std::to_wstring(runResult) +
             L"). Program tetap dijadwalkan untuk login berikutnya.\n\n"
             L"Untuk menghapus: main.exe uninstall").c_str(),
            APP_TITLE, MB_ICONWARNING);
        return 0;
    }

    MessageBoxW(nullptr,
        L"BrowserMonitor akan berjalan otomatis setiap login,\n"
        L"dan berhasil dijalankan sekarang.\n\n"
        L"Untuk menghapus: main.exe uninstall",
        APP_TITLE, MB_ICONINFORMATION);
    return 0;
}

int Uninstall() {
    RunSchtasks(std::wstring(L"/End /TN \"") + TASK_NAME + L"\"");
    const DWORD result =
        RunSchtasks(std::wstring(L"/Delete /F /TN \"") + TASK_NAME + L"\"");

    if (result != 0) {
        MessageBoxW(nullptr,
            L"Task tidak ditemukan atau gagal dihapus.",
            APP_TITLE, MB_ICONWARNING);
        return 1;
    }

    MessageBoxW(nullptr,
        L"Autostart BrowserMonitor sudah dihapus dan prosesnya dihentikan.",
        APP_TITLE, MB_ICONINFORMATION);
    return 0;
}

} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR commandLine, int) {
    const std::wstring arguments = commandLine ? commandLine : L"";
    const bool uninstall = arguments == L"uninstall";

    if (!IsElevated()) {
        DWORD elevatedExitCode = 1;
        if (!RelaunchElevated(arguments, elevatedExitCode)) {
            const DWORD error = GetLastError();
            MessageBoxW(nullptr,
                (L"Gagal menjalankan proses dengan hak administrator (kode " +
                 std::to_wstring(error) + L").").c_str(),
                APP_TITLE, MB_ICONERROR);
            return 1;
        }
        return static_cast<int>(elevatedExitCode);
    }

    return uninstall ? Uninstall() : Install();
}
