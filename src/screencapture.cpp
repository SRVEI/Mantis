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

// Menjalankan wifiinfo.exe yang berada di folder yang sama dengan program ini.
bool runWifiInfo() {
    wchar_t modulePath[MAX_PATH];
    DWORD length = GetModuleFileNameW(nullptr, modulePath, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        std::cerr << "Gagal menentukan lokasi program.\n";
        return false;
    }

    std::wstring path(modulePath, length);
    size_t slash = path.find_last_of(L"\\/");
    if (slash != std::wstring::npos) {
        path.resize(slash + 1);
    } else {
        path.clear();
    }
    path += L"wifiinfo.exe";

    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) {
        std::wcerr << L"wifiinfo.exe tidak ditemukan di folder program.\n";
        return false;
    }

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(path.c_str(), nullptr, nullptr, nullptr, FALSE, 0, nullptr, nullptr,
                        &startup, &process)) {
        std::cerr << "Gagal menjalankan wifiinfo.exe. Error: " << GetLastError() << '\n';
        return false;
    }

    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD exitCode = 0;
    GetExitCodeProcess(process.hProcess, &exitCode);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);

    if (exitCode != 0) {
        std::cerr << "wifiinfo.exe selesai dengan kode " << exitCode << ".\n";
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

    runWifiInfo();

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

    if (!CreateDirectoryW(L"captures", nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) {
        std::cerr << "Tidak dapat membuat folder captures.\n";
        return 1;
    }

    SYSTEMTIME now{};
    GetLocalTime(&now);
    wchar_t filename[128];
    swprintf_s(filename, L"captures\\screenshot_%04u%02u%02u_%02u%02u%02u.scap",
        now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond);

    std::ofstream file(filename, std::ios::binary);
    if (!file) {
        std::wcerr << L"Tidak dapat membuat file hasil.\n";
        return 1;
    }
    file.write(reinterpret_cast<const char*>(encrypted.data()), static_cast<std::streamsize>(encrypted.size()));
    file.close();
    if (!file) {
        std::wcerr << L"Gagal menulis file hasil.\n";
        return 1;
    }

    std::wcout << L"Screenshot berhasil dienkripsi: " << filename << L"\n";
    return 0;
}
