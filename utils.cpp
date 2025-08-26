#include "utils.h"
#include <windows.h>
#include <shellapi.h>
#include <string>
#include <vector>
#include <stdexcept>
#include <memory>
#include <fstream>
#include <iostream>

bool is_admin() {
    BOOL is_admin = FALSE;
    HANDLE token = NULL;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        TOKEN_ELEVATION elevation;
        DWORD size = sizeof(TOKEN_ELEVATION);
        if (GetTokenInformation(token, TokenElevation, &elevation, sizeof(elevation), &size)) {
            is_admin = elevation.TokenIsElevated;
        }
    }
    if (token) {
        CloseHandle(token);
    }
    return is_admin;
}

std::wstring execute_diskpart(const std::wstring& script) {
    // Create a temporary file for the script
    wchar_t temp_path[MAX_PATH];
    GetTempPathW(MAX_PATH, temp_path);
    wchar_t temp_file[MAX_PATH];
    GetTempFileNameW(temp_path, L"DP", 0, temp_file);

    {
        std::wofstream script_file(temp_file);
        if (!script_file) {
            throw std::runtime_error("Failed to create temp script file.");
        }
        script_file << script;
    }

    // Create pipes for stdout
    HANDLE stdout_read_handle = NULL;
    HANDLE stdout_write_handle = NULL;
    SECURITY_ATTRIBUTES sa;
    sa.nLength = sizeof(SECURITY_ATTRIBUTES);
    sa.bInheritHandle = TRUE;
    sa.lpSecurityDescriptor = NULL;

    if (!CreatePipe(&stdout_read_handle, &stdout_write_handle, &sa, 0)) {
        DeleteFileW(temp_file);
        throw std::runtime_error("Failed to create stdout pipe.");
    }

    // Set up process startup info
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.hStdError = stdout_write_handle;
    si.hStdOutput = stdout_write_handle;
    si.dwFlags |= STARTF_USESTDHANDLES;

    ZeroMemory(&pi, sizeof(pi));

    std::wstring command = L"diskpart.exe /s " + std::wstring(temp_file);

    // Create the process
    if (!CreateProcessW(NULL, &command[0], NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        CloseHandle(stdout_read_handle);
        CloseHandle(stdout_write_handle);
        DeleteFileW(temp_file);
        throw std::runtime_error("Failed to create diskpart process.");
    }

    CloseHandle(stdout_write_handle); // Close the write end of the pipe in the parent process

    // Read output from the pipe
    std::string output_mb;
    char buffer[4096];
    DWORD bytes_read;
    while (ReadFile(stdout_read_handle, buffer, sizeof(buffer) - 1, &bytes_read, NULL) && bytes_read != 0) {
        buffer[bytes_read] = '\0';
        output_mb.append(buffer);
    }

    // Convert output from OEM to wide string
    int oem_codepage = GetOEMCP();
    int wide_char_size = MultiByteToWideChar(oem_codepage, 0, output_mb.c_str(), -1, NULL, 0);
    std::wstring output_ws(wide_char_size, 0);
    MultiByteToWideChar(oem_codepage, 0, output_mb.c_str(), -1, &output_ws[0], wide_char_size);

    // Clean up
    CloseHandle(stdout_read_handle);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    DeleteFileW(temp_file);

    return output_ws;
}
