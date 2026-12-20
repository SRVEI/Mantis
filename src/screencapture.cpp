#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <gdiplus.h>
#include <bcrypt.h>
#include <objidl.h>
#include <iostream>
#include <vector>
#include <string>
#include <fstream>
#include <limits>
#include <cstdlib>

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "ole32.lib")

using namespace Gdiplus;

static constexpr ULONG SALT_SIZE = 16;
static constexpr ULONG NONCE_SIZE = 12;
static constexpr ULONG TAG_SIZE = 16;
static constexpr ULONG ITERATIONS = 300000;

bool shouldTakeScreenshot() {
    return true; // Ganti dengan kondisi milikmu.
}

bool getExecutableDirectory(std::wstring& directory) {
    wchar_t modulePath[MAX_PATH]{};
    const DWORD length = GetModuleFileNameW(nullptr, modulePath, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) return false;

    directory.assign(modulePath, length);
    const size_t slash = directory.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return false;
    directory.resize(slash + 1);
    return true;
}

bool ensureDirectory(const std::wstring& path) {
    if (CreateDirectoryW(path.c_str(), nullptr)) return true;
    if (GetLastError() != ERROR_ALREADY_EXISTS) return false;

    const DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES &&
           (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

bool createOutputDirectories(std::wstring& capturesDirectory,
                             std::wstring& wifiDirectory) {
    std::wstring executableDirectory;
    if (!getExecutableDirectory(executableDirectory)) return false;

    const std::wstring outputDirectory = executableDirectory + L"output";
    capturesDirectory = outputDirectory + L"\\captures";
    wifiDirectory = outputDirectory + L"\\wifi";

    return ensureDirectory(outputDirectory) &&
           ensureDirectory(capturesDirectory) &&
           ensureDirectory(wifiDirectory);
}

std::wstring makeTimestamp() {
    SYSTEMTIME now{};
    GetLocalTime(&now);

    wchar_t timestamp[32]{};
    swprintf_s(timestamp, L"%04u%02u%02u_%02u%02u%02u",
        now.wYear, now.wMonth, now.wDay,
        now.wHour, now.wMinute, now.wSecond);
    return timestamp;
}

// Saves read-only Wi-Fi connection diagnostics to output/wifi.
// stdout and stderr are redirected to the report file.
bool runWifiInfo(const std::wstring& wifiDirectory) {
    std::wstring executableDirectory;
    if (!getExecutableDirectory(executableDirectory)) {
        std::cerr << "Gagal menentukan lokasi program.\n";
        return false;
    }

    const std::wstring path = executableDirectory + L"wifiinfo.exe";
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) {
        std::wcerr << L"wifiinfo.exe tidak ditemukan di folder program.\n";
        return false;
    }

    const std::wstring reportPath =
        wifiDirectory + L"\\wifi-info_" + makeTimestamp() + L".txt";

    SECURITY_ATTRIBUTES security{};
    security.nLength = sizeof(security);
    security.bInheritHandle = TRUE;

    HANDLE report = CreateFileW(reportPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ,
        &security, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (report == INVALID_HANDLE_VALUE) {
        std::wcerr << L"Tidak dapat membuat laporan Wi-Fi: " << reportPath << L"\n";
        return false;
    }

    HANDLE nullInput = CreateFileW(L"NUL", GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE, &security,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (nullInput == INVALID_HANDLE_VALUE) {
        CloseHandle(report);
        DeleteFileW(reportPath.c_str());
        std::cerr << "Gagal membuka input NUL.\n";
        return false;
    }

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    startup.wShowWindow = SW_HIDE;
    startup.hStdInput = nullInput;
    startup.hStdOutput = report;
    startup.hStdError = report;

    PROCESS_INFORMATION process{};
    const BOOL started = CreateProcessW(path.c_str(), nullptr,
        nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr,
        &startup, &process);

    CloseHandle(nullInput);

    if (!started) {
        const DWORD error = GetLastError();
        const std::string message =
            "Failed to start wifiinfo.exe. Windows error: " +
            std::to_string(error) + "\n";
        DWORD written = 0;
        WriteFile(report, message.data(), static_cast<DWORD>(message.size()),
                  &written, nullptr);
        CloseHandle(report);
        std::cerr << message;
        return false;
    }

    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD exitCode = 1;
    GetExitCodeProcess(process.hProcess, &exitCode);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    FlushFileBuffers(report);
    CloseHandle(report);

    std::wcout << L"Wi-Fi report saved: " << reportPath << L"\n";
    if (exitCode != 0) {
        std::cerr << "wifiinfo.exe exited with code " << exitCode << ".\n";
        return false;
    }
    return true;
}

bool checkStatus(NTSTATUS status, const char* operation) {
    if (status < 0) {
        std::cerr << operation << " gagal. NTSTATUS: 0x" << std::hex << status << std::dec << '\n';
        return false;
    }
    return true;
}

bool randomBytes(BYTE* output, ULONG size) {
    return checkStatus(BCryptGenRandom(nullptr, output, size, BCRYPT_USE_SYSTEM_PREFERRED_RNG), "BCryptGenRandom");
}

bool deriveKey(const std::string& password, const BYTE* salt, BYTE* key) {
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    NTSTATUS status = BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG);
    if (!checkStatus(status, "BCryptOpenAlgorithmProvider")) return false;

    status = BCryptDeriveKeyPBKDF2(
        algorithm,
        reinterpret_cast<PUCHAR>(const_cast<char*>(password.data())),
        static_cast<ULONG>(password.size()),
        const_cast<PUCHAR>(salt), SALT_SIZE,
        ITERATIONS, key, 32, 0);

    BCryptCloseAlgorithmProvider(algorithm, 0);
    return checkStatus(status, "BCryptDeriveKeyPBKDF2");
}

bool encryptAesGcm(const std::vector<BYTE>& plain, const std::string& password,
                   std::vector<BYTE>& output) {
    BYTE salt[SALT_SIZE]{}, nonce[NONCE_SIZE]{}, tag[TAG_SIZE]{}, key[32]{};
    if (!randomBytes(salt, SALT_SIZE) || !randomBytes(nonce, NONCE_SIZE)) return false;
    if (!deriveKey(password, salt, key)) return false;

    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_KEY_HANDLE keyHandle = nullptr;
    NTSTATUS status = BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_AES_ALGORITHM, nullptr, 0);
    if (!checkStatus(status, "BCryptOpenAlgorithmProvider AES")) return false;

    status = BCryptSetProperty(algorithm, BCRYPT_CHAINING_MODE,
        reinterpret_cast<PUCHAR>(const_cast<wchar_t*>(BCRYPT_CHAIN_MODE_GCM)),
        sizeof(BCRYPT_CHAIN_MODE_GCM), 0);
    if (!checkStatus(status, "BCryptSetProperty")) {
        BCryptCloseAlgorithmProvider(algorithm, 0);
        return false;
    }

    DWORD keyObjectSize = 0, resultSize = 0;
    status = BCryptGetProperty(algorithm, BCRYPT_OBJECT_LENGTH,
        reinterpret_cast<PUCHAR>(&keyObjectSize), sizeof(keyObjectSize), &resultSize, 0);
    if (!checkStatus(status, "BCryptGetProperty")) {
        BCryptCloseAlgorithmProvider(algorithm, 0);
        return false;
    }

    std::vector<BYTE> keyObject(keyObjectSize);
    status = BCryptGenerateSymmetricKey(algorithm, &keyHandle, keyObject.data(), keyObjectSize, key, sizeof(key), 0);
    SecureZeroMemory(key, sizeof(key));
    if (!checkStatus(status, "BCryptGenerateSymmetricKey")) {
        BCryptCloseAlgorithmProvider(algorithm, 0);
        return false;
    }

    std::vector<BYTE> cipher(plain.size());
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO authInfo;
    BCRYPT_INIT_AUTH_MODE_INFO(authInfo);
    authInfo.pbNonce = nonce;
    authInfo.cbNonce = NONCE_SIZE;
    authInfo.pbTag = tag;
    authInfo.cbTag = TAG_SIZE;

    ULONG written = 0;
    status = BCryptEncrypt(keyHandle,
        const_cast<PUCHAR>(plain.data()), static_cast<ULONG>(plain.size()),
        &authInfo, nullptr, 0, cipher.data(), static_cast<ULONG>(cipher.size()), &written, 0);

    BCryptDestroyKey(keyHandle);
    BCryptCloseAlgorithmProvider(algorithm, 0);
    if (!checkStatus(status, "BCryptEncrypt")) return false;
    cipher.resize(written);

    // File format: magic(8), iterations(4), salt(16), nonce(12), tag(16), ciphertext.
    const BYTE magic[8] = {'S','C','R','E','E','N','1','\0'};
    output.insert(output.end(), magic, magic + sizeof(magic));
    for (int i = 0; i < 4; ++i) output.push_back(static_cast<BYTE>((ITERATIONS >> (i * 8)) & 0xff));
    output.insert(output.end(), salt, salt + SALT_SIZE);
    output.insert(output.end(), nonce, nonce + NONCE_SIZE);
    output.insert(output.end(), tag, tag + TAG_SIZE);
    output.insert(output.end(), cipher.begin(), cipher.end());
    return true;
}

bool capturePng(std::vector<BYTE>& png) {
    const int x = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int y = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int width = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    const int height = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (width <= 0 || height <= 0) return false;

    HDC screen = GetDC(nullptr);
    HDC memory = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, width, height);
    if (!screen || !memory || !bitmap) {
        if (bitmap) DeleteObject(bitmap);
        if (memory) DeleteDC(memory);
        if (screen) ReleaseDC(nullptr, screen);
        return false;
    }

    HGDIOBJ old = SelectObject(memory, bitmap);
    BOOL copied = BitBlt(memory, 0, 0, width, height, screen, x, y, SRCCOPY | CAPTUREBLT);
    SelectObject(memory, old);
    ReleaseDC(nullptr, screen);
    DeleteDC(memory);
    if (!copied) {
        DeleteObject(bitmap);
        return false;
    }

    Bitmap image(bitmap, nullptr);
    DeleteObject(bitmap);
    IStream* stream = nullptr;
    if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &stream))) return false;

    CLSID pngEncoder{};
    UINT count = 0, bytes = 0;
    GetImageEncodersSize(&count, &bytes);
    std::vector<BYTE> encoderData(bytes);
    bool found = false;
    if (bytes && GetImageEncoders(count, bytes, reinterpret_cast<ImageCodecInfo*>(encoderData.data())) == Ok) {
        auto* codecs = reinterpret_cast<ImageCodecInfo*>(encoderData.data());
        for (UINT i = 0; i < count; ++i) {
            if (wcscmp(codecs[i].MimeType, L"image/png") == 0) {
                pngEncoder = codecs[i].Clsid;
                found = true;
                break;
            }
        }
    }

    bool success = found && image.Save(stream, &pngEncoder, nullptr) == Ok;
    if (success) {
        HGLOBAL handle = nullptr;
        if (SUCCEEDED(GetHGlobalFromStream(stream, &handle))) {
            SIZE_T size = GlobalSize(handle);
            void* data = GlobalLock(handle);
            if (data && size) {
                auto* begin = static_cast<BYTE*>(data);
                png.assign(begin, begin + size);
                GlobalUnlock(handle);
            } else success = false;
        } else success = false;
    }
    stream->Release();
    return success && !png.empty();
}

int wmain() {
    if (!shouldTakeScreenshot()) {
        std::wcout << L"Kondisi false; screenshot tidak dibuat.\n";
        return 0;
    }

    std::wstring capturesDirectory;
    std::wstring wifiDirectory;
    if (!createOutputDirectories(capturesDirectory, wifiDirectory)) {
        std::cerr << "Tidak dapat membuat folder output.\n";
        return 1;
    }

    if (!runWifiInfo(wifiDirectory)) {
        std::cerr << "Laporan Wi-Fi tidak berhasil dibuat.\n";
    }

    // Password tetap: screenshot langsung dienkripsi tanpa prompt.
    std::string password = "encprpy";

    ULONG_PTR gdiplusToken = 0;
    GdiplusStartupInput startup;
    if (GdiplusStartup(&gdiplusToken, &startup, nullptr) != Ok) {
        std::cerr << "GDI+ gagal dimulai.\n";
        SecureZeroMemory(password.data(), password.size());
        return 1;
    }

    std::vector<BYTE> png, encrypted;
    bool success = capturePng(png);
    if (success) success = encryptAesGcm(png, password, encrypted);

    SecureZeroMemory(password.data(), password.size());
    GdiplusShutdown(gdiplusToken);

    if (!success) {
        std::cerr << "Screenshot atau enkripsi gagal.\n";
        return 1;
    }

    const std::wstring filename =
        capturesDirectory + L"\\screenshot_" + makeTimestamp() + L".scap";

    if (encrypted.size() > std::numeric_limits<DWORD>::max()) {
        std::cerr << "Screenshot output is too large.\n";
        return 1;
    }

    HANDLE outputFile = CreateFileW(filename.c_str(), GENERIC_WRITE, 0, nullptr,
        CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (outputFile == INVALID_HANDLE_VALUE) {
        std::wcerr << L"Tidak dapat membuat file hasil: " << filename << L"\n";
        return 1;
    }

    DWORD written = 0;
    const BOOL writeSuccess = WriteFile(outputFile, encrypted.data(),
        static_cast<DWORD>(encrypted.size()), &written, nullptr);
    const BOOL flushSuccess = writeSuccess && FlushFileBuffers(outputFile);
    CloseHandle(outputFile);

    if (!flushSuccess || written != encrypted.size()) {
        DeleteFileW(filename.c_str());
        std::wcerr << L"Gagal menulis file hasil.\n";
        return 1;
    }

    std::wcout << L"Screenshot berhasil dienkripsi: " << filename << L"\n";
    return 0;
}
