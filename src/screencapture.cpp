#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <gdiplus.h>
#include <objidl.h>
#include <iostream>
#include <vector>
#include <string>
#include <fstream>
#include <limits>
#include <cstdlib>

#ifdef _MSC_VER
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "ole32.lib")
#endif

using namespace Gdiplus;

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
    swprintf_s(timestamp, L"%04u%02u%02u_%02u%02u%02u_%03u",
        now.wYear, now.wMonth, now.wDay,
        now.wHour, now.wMinute, now.wSecond, now.wMilliseconds);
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
    const DWORD attributes = GetFileAttributesW(path.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES ||
        (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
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
    const std::wstring commandLine = L"\"" + path + L"\"";
    std::vector<wchar_t> commandBuffer(commandLine.begin(), commandLine.end());
    commandBuffer.push_back(L'\0');

    const BOOL started = CreateProcessW(path.c_str(), commandBuffer.data(),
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

    const DWORD waitResult = WaitForSingleObject(process.hProcess, INFINITE);
    DWORD exitCode = 1;
    DWORD processError = ERROR_SUCCESS;
    bool processStatusOk = waitResult == WAIT_OBJECT_0;
    if (processStatusOk) {
        if (!GetExitCodeProcess(process.hProcess, &exitCode)) {
            processError = GetLastError();
            processStatusOk = false;
        }
    } else {
        processError = waitResult == WAIT_FAILED ? GetLastError() : ERROR_GEN_FAILURE;
    }

    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    const BOOL flushSuccess = FlushFileBuffers(report);
    const DWORD flushError = flushSuccess ? ERROR_SUCCESS : GetLastError();
    CloseHandle(report);

    if (!processStatusOk) {
        std::cerr << "Could not verify wifiinfo.exe completion. Windows error: "
                  << processError << "\n";
        return false;
    }
    if (!flushSuccess) {
        std::cerr << "Could not flush the Wi-Fi report. Windows error: "
                  << flushError << "\n";
        return false;
    }

    std::wcout << L"Wi-Fi report saved: " << reportPath << L"\n";
    if (exitCode != 0) {
        std::cerr << "wifiinfo.exe exited with code " << exitCode << ".\n";
        return false;
    }
    return true;
}

bool capturePng(std::vector<BYTE>& png) {
    const int x = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int y = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int width = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    const int height = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (width <= 0 || height <= 0) return false;

    HDC screen = GetDC(nullptr);
    if (!screen) return false;

    HDC memory = CreateCompatibleDC(screen);
    if (!memory) {
        ReleaseDC(nullptr, screen);
        return false;
    }

    HBITMAP bitmap = CreateCompatibleBitmap(screen, width, height);
    if (!bitmap) {
        DeleteDC(memory);
        ReleaseDC(nullptr, screen);
        return false;
    }

    HGDIOBJ old = SelectObject(memory, bitmap);
    if (!old || old == HGDI_ERROR) {
        DeleteObject(bitmap);
        DeleteDC(memory);
        ReleaseDC(nullptr, screen);
        return false;
    }

    const BOOL copied = BitBlt(memory, 0, 0, width, height, screen, x, y,
                               SRCCOPY | CAPTUREBLT);
    SelectObject(memory, old);
    ReleaseDC(nullptr, screen);
    DeleteDC(memory);
    if (!copied) {
        DeleteObject(bitmap);
        return false;
    }

    IStream* stream = nullptr;
    if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &stream))) {
        DeleteObject(bitmap);
        return false;
    }

    bool success = false;
    {
        // Keep the source HBITMAP alive until the GDI+ Bitmap wrapper is destroyed.
        Bitmap image(bitmap, nullptr);

        CLSID pngEncoder{};
        UINT count = 0, bytes = 0;
        GetImageEncodersSize(&count, &bytes);
        std::vector<BYTE> encoderData(bytes);
        bool found = false;
        if (bytes && GetImageEncoders(count, bytes,
                reinterpret_cast<ImageCodecInfo*>(encoderData.data())) == Ok) {
            auto* codecs = reinterpret_cast<ImageCodecInfo*>(encoderData.data());
            for (UINT i = 0; i < count; ++i) {
                if (wcscmp(codecs[i].MimeType, L"image/png") == 0) {
                    pngEncoder = codecs[i].Clsid;
                    found = true;
                    break;
                }
            }
        }

        success = found && image.Save(stream, &pngEncoder, nullptr) == Ok;
        if (success) {
            STATSTG streamInfo{};
            HGLOBAL handle = nullptr;
            if (SUCCEEDED(stream->Stat(&streamInfo, STATFLAG_NONAME)) &&
                SUCCEEDED(GetHGlobalFromStream(stream, &handle)) &&
                streamInfo.cbSize.QuadPart <=
                    static_cast<ULONGLONG>(std::numeric_limits<SIZE_T>::max())) {
                const SIZE_T size = static_cast<SIZE_T>(streamInfo.cbSize.QuadPart);
                const SIZE_T capacity = GlobalSize(handle);
                void* data = GlobalLock(handle);
                if (data && size > 0 && size <= capacity) {
                    auto* begin = static_cast<BYTE*>(data);
                    png.assign(begin, begin + size);
                    GlobalUnlock(handle);
                } else {
                    if (data) GlobalUnlock(handle);
                    success = false;
                }
            } else {
                success = false;
            }
        }
    }

    stream->Release();
    DeleteObject(bitmap);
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

    ULONG_PTR gdiplusToken = 0;
    GdiplusStartupInput startup;
    if (GdiplusStartup(&gdiplusToken, &startup, nullptr) != Ok) {
        std::cerr << "GDI+ gagal dimulai.\n";
        return 1;
    }

    std::vector<BYTE> png;
    const bool success = capturePng(png);
    GdiplusShutdown(gdiplusToken);

    if (!success) {
        std::cerr << "Screenshot PNG gagal dibuat.\n";
        return 1;
    }

    if (png.size() > std::numeric_limits<DWORD>::max()) {
        std::cerr << "Screenshot output is too large.\n";
        return 1;
    }

    const std::wstring filename =
        capturesDirectory + L"\\screenshot_" + makeTimestamp() + L".png";

    HANDLE outputFile = CreateFileW(filename.c_str(), GENERIC_WRITE, 0, nullptr,
        CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (outputFile == INVALID_HANDLE_VALUE) {
        std::wcerr << L"Tidak dapat membuat file hasil: " << filename << L"\n";
        return 1;
    }

    DWORD written = 0;
    const BOOL writeSuccess = WriteFile(outputFile, png.data(),
        static_cast<DWORD>(png.size()), &written, nullptr);
    const BOOL flushSuccess = writeSuccess && FlushFileBuffers(outputFile);
    CloseHandle(outputFile);

    if (!flushSuccess || written != png.size()) {
        DeleteFileW(filename.c_str());
        std::wcerr << L"Gagal menulis file PNG.\n";
        return 1;
    }

    std::wcout << L"Screenshot PNG saved (unencrypted): " << filename << L"\n";
    return 0;
}
