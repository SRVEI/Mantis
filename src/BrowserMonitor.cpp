#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cwctype>
#include <string>
#include <unordered_map>
#include <vector>

// ============================================================
// 1. KEYWORD CONFIG
// ============================================================
// TAMBAHKAN KEYWORD SECARA MANUAL DI SINI.
// Keyword tidak membedakan huruf besar dan kecil.

const std::vector<std::wstring> KEYWORDS = {
    L"youtube",
    L"facebook",
    L"instagram",
    // L"keyword_baru",
};

// ============================================================
// 2. COOLDOWN CONFIG
// ============================================================
// Jeda minimum sebelum keyword yang sama dapat memicu aksi lagi.

constexpr int COOLDOWN_SECONDS = 10;
constexpr DWORD MONITOR_INTERVAL_MS = 500;

// ============================================================
// DATA STRUCTURES
// ============================================================

struct BrowserWindow {
    HWND handle{};
    std::wstring title;
};

using Clock = std::chrono::steady_clock;
std::unordered_map<std::wstring, Clock::time_point> lastTriggered;

// ============================================================
// STRING UTILITIES
// ============================================================

std::wstring ToLower(std::wstring value) {
    std::transform(value.begin(), value.end(), value.begin(),
        [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
    return value;
}

// ============================================================
// BROWSER DETECTION
// ============================================================

bool IsBrowserProcess(HWND hwnd) {
    DWORD processId = 0;
    GetWindowThreadProcessId(hwnd, &processId);

    HANDLE process = OpenProcess(
        PROCESS_QUERY_LIMITED_INFORMATION,
        FALSE,
        processId
    );

    if (!process) return false;

    wchar_t path[MAX_PATH]{};
    DWORD size = MAX_PATH;
    const bool success = QueryFullProcessImageNameW(
        process, 0, path, &size
    ) != FALSE;

    CloseHandle(process);
    if (!success) return false;

    std::wstring executable(path);
    const size_t separator = executable.find_last_of(L"\\/");
    if (separator != std::wstring::npos)
        executable = executable.substr(separator + 1);

    executable = ToLower(executable);

    static const std::vector<std::wstring> browsers = {
        L"chrome.exe",
        L"msedge.exe",
        L"firefox.exe",
        L"brave.exe",
        L"opera.exe",
        L"vivaldi.exe"
    };

    return std::find(browsers.begin(), browsers.end(), executable)
        != browsers.end();
}

BOOL CALLBACK EnumBrowserCallback(HWND hwnd, LPARAM parameter) {
    if (!IsWindowVisible(hwnd) || !IsBrowserProcess(hwnd))
        return TRUE;

    const int length = GetWindowTextLengthW(hwnd);
    if (length <= 0) return TRUE;

    std::wstring title(static_cast<size_t>(length) + 1, L'\0');
    const int copied = GetWindowTextW(hwnd, title.data(), length + 1);
    if (copied <= 0) return TRUE;

    title.resize(static_cast<size_t>(copied));

    auto* windows = reinterpret_cast<std::vector<BrowserWindow>*>(parameter);
    windows->push_back({ hwnd, std::move(title) });
    return TRUE;
}

std::vector<BrowserWindow> GetBrowserWindows() {
    std::vector<BrowserWindow> windows;
    EnumWindows(EnumBrowserCallback, reinterpret_cast<LPARAM>(&windows));
    return windows;
}

// ============================================================
// 3. KEYWORD MATCHER
// ============================================================

std::wstring MatchKeyword(
    const std::wstring& title,
    const std::vector<std::wstring>& keywords
) {
    const std::wstring normalizedTitle = ToLower(title);

    for (const auto& keyword : keywords) {
        if (keyword.empty()) continue;

        if (normalizedTitle.find(ToLower(keyword)) != std::wstring::npos)
            return keyword;
    }

    return L"";
}

// ============================================================
// 4. COOLDOWN HANDLER
// ============================================================

bool CanTrigger(const std::wstring& keyword) {
    const auto now = Clock::now();
    const auto found = lastTriggered.find(keyword);

    if (found != lastTriggered.end()) {
        const auto elapsed = std::chrono::duration_cast<
            std::chrono::seconds
        >(now - found->second).count();

        if (elapsed < COOLDOWN_SECONDS)
            return false;
    }

    lastTriggered[keyword] = now;
    return true;
}

// ============================================================
// 5. ACTION HANDLER
// ============================================================
// TEMPAT MEMASUKKAN FUNGSI C++ SECARA MANUAL.
// Tambahkan fungsi milik aplikasi Anda di bagian ini.
// Gunakan keyword untuk menentukan aksi yang akan dijalankan.

void ExecuteAction(
    const std::wstring& keyword,
    const std::wstring& browserTitle
) {
    // Tidak ada aksi eksternal saat keyword terdeteksi.
    (void)keyword;
    (void)browserTitle;
}

// ============================================================
// 6. MAIN MONITOR LOOP
// ============================================================

int WINAPI wWinMain(
    HINSTANCE,
    HINSTANCE,
    PWSTR,
    int
) {
    while (true) {
        const auto browsers = GetBrowserWindows();

        for (const auto& browser : browsers) {
            const auto keyword = MatchKeyword(browser.title, KEYWORDS);

            if (keyword.empty())
                continue;

            if (!CanTrigger(keyword))
                continue;

            ExecuteAction(keyword, browser.title);
        }

        Sleep(MONITOR_INTERVAL_MS);
    }

    return 0;
}
