// =============================================================
//  wifikeys.cpp  (Windows, C++17)
//
//  Menampilkan password profil Wi-Fi yang sedang aktif. Nama profil
//  diambil dari keluaran wifiinfo.exe (baris "Profile:") yang berada
//  di folder yang sama dengan program ini, lalu password-nya diambil
//  dengan memanggil:
//      netsh wlan show profile name="<nama>" key=clear
//
//  Jika nama tidak didapat dari wifiinfo.exe, program memakai daftar
//  profil netsh wlan show profiles sebagai cadangan.
//
//  Build (MSVC)  : cl /std:c++17 /utf-8 /EHsc wifikeys.cpp
//  Build (MinGW) : g++ -std=c++17 wifikeys.cpp -o wifikeys.exe
//
//  Jalankan dari cmd/PowerShell. Untuk sebagian profil Windows
//  meminta hak Administrator agar "key=clear" mengeluarkan isi kunci.
// =============================================================

#include <windows.h>
#include <cwctype>
#include <string>
#include <vector>
#include <iostream>

namespace {

// ------------------------- util string -------------------------

std::wstring trim(const std::wstring& s) {
    const wchar_t* ws = L" \t\r\n";
    const size_t b = s.find_first_not_of(ws);
    if (b == std::wstring::npos) return std::wstring();
    const size_t e = s.find_last_not_of(ws);
    return s.substr(b, e - b + 1);
}

std::wstring lower(std::wstring s) {
    for (size_t i = 0; i < s.size(); ++i)
        s[i] = static_cast<wchar_t>(std::towlower(s[i]));
    return s;
}

bool contains(const std::wstring& hay, const wchar_t* needle) {
    return hay.find(needle) != std::wstring::npos;
}

std::string toUtf8(const std::wstring& w) {
    if (w.empty()) return std::string();
    const int need = ::WideCharToMultiByte(CP_UTF8, 0, w.data(),
                                           static_cast<int>(w.size()),
                                           nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(need), '\0');
    ::WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()),
                          &out[0], need, nullptr, nullptr);
    return out;
}

void say(const std::wstring& w)   { std::cout << toUtf8(w); }
void sayln(const std::wstring& w) { say(w); std::cout << '\n'; }

// Output netsh berupa byte dengan codepage konsol. Coba UTF-8 dulu,
// lalu codepage konsol / OEM / ANSI sebagai cadangan.
std::wstring decodeBytes(const std::string& bytes) {
    if (bytes.empty()) return std::wstring();

    struct Attempt { UINT cp; DWORD flags; };
    const Attempt attempts[] = {
        { CP_UTF8, MB_ERR_INVALID_CHARS },
        { ::GetConsoleOutputCP(), 0 },
        { ::GetOEMCP(), 0 },
        { ::GetACP(), 0 },
    };

    for (size_t i = 0; i < sizeof(attempts) / sizeof(attempts[0]); ++i) {
        if (attempts[i].cp == 0) continue;
        const int need = ::MultiByteToWideChar(attempts[i].cp, attempts[i].flags,
                                               bytes.data(), static_cast<int>(bytes.size()),
                                               nullptr, 0);
        if (need <= 0) continue;
        std::wstring out(static_cast<size_t>(need), L'\0');
        if (::MultiByteToWideChar(attempts[i].cp, attempts[i].flags,
                                  bytes.data(), static_cast<int>(bytes.size()),
                                  &out[0], need) == need)
            return out;
    }
    return std::wstring();
}

std::vector<std::wstring> splitLines(const std::wstring& text) {
    std::vector<std::wstring> lines;
    size_t pos = 0;
    while (pos < text.size()) {
        size_t nl = text.find(L'\n', pos);
        if (nl == std::wstring::npos) nl = text.size();
        std::wstring line = text.substr(pos, nl - pos);
        pos = nl + 1;
        if (!line.empty() && line[line.size() - 1] == L'\r')
            line.erase(line.size() - 1);
        lines.push_back(line);
    }
    return lines;
}

std::wstring selfPath() {
    wchar_t path[MAX_PATH]{};
    const DWORD length = ::GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) return std::wstring();
    return std::wstring(path, length);
}

// Jalankan proses dan tangkap seluruh stdout + stderr.
std::wstring runProcess(const std::wstring& application, const std::wstring& cmdline) {
    SECURITY_ATTRIBUTES sa;
    sa.nLength = sizeof(sa);
    sa.lpSecurityDescriptor = nullptr;
    sa.bInheritHandle = TRUE;

    HANDLE rd = nullptr, wr = nullptr;
    if (!::CreatePipe(&rd, &wr, &sa, 0)) return std::wstring();
    ::SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si;
    ::ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = wr;
    si.hStdError = wr;
    si.hStdInput = nullptr;

    PROCESS_INFORMATION pi;
    ::ZeroMemory(&pi, sizeof(pi));

    std::vector<wchar_t> buf(cmdline.begin(), cmdline.end());
    buf.push_back(L'\0');

    const BOOL ok = ::CreateProcessW(application.empty() ? nullptr : application.c_str(),
                                     buf.data(), nullptr, nullptr, TRUE,
                                     CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);

    ::CloseHandle(wr);
    if (!ok) { ::CloseHandle(rd); return std::wstring(); }

    std::string raw;
    char chunk[4096];
    DWORD got = 0;
    while (::ReadFile(rd, chunk, sizeof(chunk), &got, nullptr) && got > 0)
        raw.append(chunk, got);

    ::WaitForSingleObject(pi.hProcess, 5000);
    ::CloseHandle(pi.hProcess);
    ::CloseHandle(pi.hThread);
    ::CloseHandle(rd);

    return decodeBytes(raw);
}

std::wstring run(const std::wstring& cmdline) {
    return runProcess(std::wstring(), L"cmd.exe /d /c " + cmdline);
}

bool splitField(const std::wstring& line, std::wstring* label, std::wstring* value) {
    const size_t c = line.find(L':');
    if (c == std::wstring::npos) return false;
    if (label) *label = trim(line.substr(0, c));
    if (value) *value = trim(line.substr(c + 1));
    return true;
}

// Ambil nama profil dari keluaran `wifiinfo.exe`:
//      Profile: <nama>
// Bila tidak ada, pakai baris SSID sebagai cadangan.
std::wstring profileNameFromWifiInfo() {
    const std::wstring self = selfPath();
    if (self.empty()) {
        sayln(L"[!] Gagal menentukan lokasi program.");
        return std::wstring();
    }

    // wifiinfo.exe ada di folder yang sama dengan program ini.
    std::wstring wifiInfoPath = self;
    const size_t slash = wifiInfoPath.find_last_of(L"\\/");
    if (slash != std::wstring::npos)
        wifiInfoPath.resize(slash + 1);
    else
        wifiInfoPath.clear();
    wifiInfoPath += L"wifiinfo.exe";

    if (::GetFileAttributesW(wifiInfoPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
        sayln(L"[!] wifiinfo.exe tidak ditemukan di folder program.");
        return std::wstring();
    }

    const std::wstring dump = runProcess(wifiInfoPath, L"\"" + wifiInfoPath + L"\"");
    if (dump.empty()) {
        sayln(L"[!] Keluaran wifiinfo kosong atau gagal dijalankan.");
        return std::wstring();
    }

    std::wstring fallbackSsid;
    const std::vector<std::wstring> lines = splitLines(dump);
    for (size_t i = 0; i < lines.size(); ++i) {
        std::wstring label, value;
        if (!splitField(lines[i], &label, &value)) continue;
        if (value.empty()) continue;

        const std::wstring l = lower(label);
        if (l == L"profile") return value;
        if (l == L"ssid" && value != L"(hidden)" && fallbackSsid.empty())
            fallbackSsid = value;
    }
    return fallbackSsid;
}

// Baris daftar profil selalu menjorok (spasi/tab) dan berpola
// "<label> : <nama profil>". Header tidak menjorok sehingga terabaikan.
std::vector<std::wstring> parseProfiles(const std::wstring& dump) {
    std::vector<std::wstring> names;
    const std::vector<std::wstring> lines = splitLines(dump);

    for (size_t i = 0; i < lines.size(); ++i) {
        const std::wstring& line = lines[i];
        if (line.size() < 2) continue;
        if (line[0] != L' ' && line[0] != L'\t') continue;

        std::wstring label, value;
        if (!splitField(line, &label, &value)) continue;
        if (value.empty()) continue;

        bool dup = false;
        for (size_t j = 0; j < names.size(); ++j)
            if (names[j] == value) { dup = true; break; }
        if (!dup) names.push_back(value);
    }
    return names;
}

// Kata pada label yang menandakan baris berisi kunci (multi-bahasa).
const wchar_t* const keyWords[] = {
    L"key",                 // en
    L"kunci",               // id
    L"clave",               // es
    L"cl\u00e9",            // fr  (clé)
    L"clef",                // fr
    L"schl\u00fcssel",      // de  (schlüssel)
    L"schluessel",          // de
    L"chiave",              // it
    L"chave",               // pt
    L"clau",                // ca
    L"sleutel",             // nl
    L"nyckel",              // sv
    L"n\u00f8kkel",         // no  (nøkkel)
    L"klucz",               // pl
    L"kl\u00ed\u010d",      // cs  (klíč)
    L"k\u013e\u00fa\u010d", // sk  (kľúč)
    L"kulcs",               // hu
    L"avain",               // fi
    L"anahtar",             // tr
    L"\u043a\u043b\u044e\u0447",        // ru  (ключ)
    L"\u5bc6\u94a5",                    // zh-CN (密钥)
    L"\u5bc6\u9470",                    // zh-TW (密鑰)
    L"\u30ad\u30fc",                    // ja  (キー)
    L"\ud0a4",                          // ko  (키)
};

// Nilai status "ada / tidak ada" -> bukan password.
const wchar_t* const statusValues[] = {
    L"present", L"absent", L"ada", L"tidak ada",
    L"vorhanden", L"nicht vorhanden", L"pr\u00e9sent",
    L"(none)", L"(tidak ada)",
};

std::wstring extractKey(const std::wstring& dump) {
    std::wstring found;
    const std::vector<std::wstring> lines = splitLines(dump);

    for (size_t i = 0; i < lines.size(); ++i) {
        std::wstring label, value;
        if (!splitField(lines[i], &label, &value)) continue;
        if (value.empty()) continue;

        const std::wstring l = lower(label);
        bool isKeyLine = false;
        for (size_t k = 0; k < sizeof(keyWords) / sizeof(keyWords[0]); ++k)
            if (contains(l, keyWords[k])) { isKeyLine = true; break; }
        if (!isKeyLine) continue;

        const std::wstring v = lower(value);
        bool isStatus = false;
        for (size_t k = 0; k < sizeof(statusValues) / sizeof(statusValues[0]); ++k)
            if (v == trim(statusValues[k])) { isStatus = true; break; }
        if (isStatus) continue;

        // "Key Content" muncul setelah "Security key", jadi ambil yang terakhir.
        found = value;
    }
    return found;
}

} // namespace

int main() {
    std::ios::sync_with_stdio(false);

    sayln(L"[*] Mengambil nama jaringan dari wifiinfo ...");
    const std::wstring wifiName = profileNameFromWifiInfo();

    std::vector<std::wstring> profiles;
    if (!wifiName.empty()) {
        sayln(L"[*] Nama dari wifiinfo : " + wifiName);
        profiles.push_back(wifiName);
    } else {
        sayln(L"[!] Nama dari wifiinfo tidak tersedia, memakai daftar profil netsh.");
        sayln(L"[*] Mengambil daftar profil Wi-Fi (netsh wlan show profiles) ...");
        const std::wstring listDump = run(L"netsh wlan show profiles");
        profiles = parseProfiles(listDump);

        if (profiles.empty()) {
            sayln(L"[!] Tidak ada profil Wi-Fi yang terbaca.");
            sayln(L"    Pastikan adapter WLAN aktif dan program dijalankan sebagai Administrator.");
            sayln(L"    Keluaran mentah:");
            const std::vector<std::wstring> lines = splitLines(listDump);
            for (size_t i = 0; i < lines.size(); ++i) sayln(L"    " + lines[i]);
            return 1;
        }
    }

    sayln(L"[*] Ditemukan " + std::to_wstring(profiles.size()) + L" profil.\n");

    size_t withKey = 0;
    for (size_t i = 0; i < profiles.size(); ++i) {
        const std::wstring& name = profiles[i];

        // Nama profil tidak boleh mengandung tanda kutip ganda.
        std::wstring safe;
        for (size_t c = 0; c < name.size(); ++c)
            if (name[c] != L'"') safe += name[c];

        const std::wstring dump =
            run(L"netsh wlan show profile name=\"" + safe + L"\" key=clear");
        const std::wstring key = extractKey(dump);

        sayln(L"--------------------------------------------------------------");
        sayln(L"Profil   : " + name);

        if (!key.empty()) {
            sayln(L"Password : " + key);
            ++withKey;
        } else {
            sayln(L"Password : (tidak ditemukan / tidak tersedia)");
            sayln(L"           jaringan terbuka, WPA-Enterprise, atau butuh Administrator.");
            const std::vector<std::wstring> lines = splitLines(dump);
            for (size_t j = 0; j < lines.size(); ++j)
                if (!trim(lines[j]).empty()) sayln(L"    " + lines[j]);
        }
    }

    sayln(L"--------------------------------------------------------------");
    sayln(L"Selesai. " + std::to_wstring(withKey) + L" dari " +
          std::to_wstring(profiles.size()) + L" profil punya password tersimpan.");
    return 0;
}
