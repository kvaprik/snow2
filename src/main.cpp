#include <windows.h>
#include <shellapi.h>
#include <cstdio>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <string>
#include <system_error>

namespace fs = std::filesystem;

namespace ui {
    void set_color(WORD attr) {
        SetConsoleOutputCP(CP_UTF8);
        HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
        if (h != INVALID_HANDLE_VALUE) {
            SetConsoleTextAttribute(h, attr);
        }
    }

    void banner() {
        set_color(FOREGROUND_GREEN | FOREGROUND_INTENSITY);
        std::cout << R"(
  __        ___       ____ _                  
  \ \      / (_)_ __ / ___| | ___  __ _ _ __  
   \ \ /\ / /| | '_ \ |   | |/ _ \/ _` | '_ \ 
    \ V  V / | | | | | |___| |  __/ (_| | | | |
     \_/\_/  |_|_| |_|\____|_|\___|\__,_|_| |_|
)";
        set_color(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
        std::cout << "  Safe Windows Cleanup & Diagnostics (C++20)\n\n";
    }

    void ok(const std::string& msg) {
        set_color(FOREGROUND_GREEN | FOREGROUND_INTENSITY);
        std::cout << "[OK]   ";
        set_color(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
        std::cout << msg << '\n';
    }

    void warn(const std::string& msg) {
        set_color(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY);
        std::cout << "[WARN] ";
        set_color(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
        std::cout << msg << '\n';
    }
}

struct CleanStats {
    std::uintmax_t files_deleted = 0;
    std::uintmax_t bytes_freed = 0;
    std::uintmax_t skipped = 0;
};

CleanStats clean_temp_dir(const fs::path& dir, bool dry_run) {
    CleanStats stats{};
    std::error_code ec;
    if (!fs::exists(dir, ec)) {
        return stats;
    }

    for (const auto& entry : fs::recursive_directory_iterator(
             dir, fs::directory_options::skip_permission_denied, ec)) {
        std::error_code item_ec;
        if (entry.is_regular_file(item_ec)) {
            const auto sz = entry.file_size(item_ec);
            const std::uintmax_t safe_sz = item_ec ? 0 : sz;
            if (!dry_run) {
                if (fs::remove(entry.path(), item_ec)) {
                    stats.files_deleted++;
                    stats.bytes_freed += safe_sz;
                } else {
                    stats.skipped++;
                }
            } else {
                stats.files_deleted++;
                stats.bytes_freed += safe_sz;
            }
        }
    }
    return stats;
}

int run_cmd(const std::wstring& cmd) {
    STARTUPINFOW si{};
    PROCESS_INFORMATION pi{};
    si.cb = sizeof(si);
    std::wstring mutable_cmd = cmd;

    if (!CreateProcessW(nullptr, mutable_cmd.data(), nullptr, nullptr, FALSE,
                        CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        return -1;
    }
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return static_cast<int>(code);
}

std::string format_mb(std::uintmax_t bytes) {
    const double mb = static_cast<double>(bytes) / (1024.0 * 1024.0);
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.2f MB", mb);
    return buf;
}

std::string narrow_root(const std::wstring& root) {
    if (root.empty()) return {};
    const int needed = WideCharToMultiByte(CP_UTF8, 0, root.data(),
                                           static_cast<int>(root.size()),
                                           nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(CP_UTF8, 0, root.data(), static_cast<int>(root.size()),
                        out.data(), needed, nullptr, nullptr);
    return out;
}

void print_disk_free(const std::wstring& root) {
    ULARGE_INTEGER free_bytes{}, total_bytes{}, total_free{};
    if (GetDiskFreeSpaceExW(root.c_str(), &free_bytes, &total_bytes, &total_free)) {
        ui::ok("Свободно на " + narrow_root(root) + " " +
               format_mb(free_bytes.QuadPart) + " / " + format_mb(total_bytes.QuadPart));
    }
}

int wmain(int argc, wchar_t* argv[]) {
    bool dry_run = false;
    bool flush_dns = false;

    for (int i = 1; i < argc; ++i) {
        const std::wstring arg = argv[i];
        if (arg == L"--dry-run") dry_run = true;
        if (arg == L"--flush-dns") flush_dns = true;
    }

    ui::banner();
    if (dry_run) {
        ui::warn("Режим --dry-run: файлы не удаляются.");
    }

    print_disk_free(L"C:\\");

    wchar_t temp_buf[MAX_PATH]{};
    if (GetTempPathW(MAX_PATH, temp_buf) > 0) {
        const fs::path temp_path(temp_buf);
        const auto stats = clean_temp_dir(temp_path, dry_run);
        ui::ok("TEMP: файлов " + std::to_string(stats.files_deleted) +
               ", освобождено ~" + format_mb(stats.bytes_freed) +
               ", пропущено " + std::to_string(stats.skipped));
    }

    if (flush_dns) {
        const int rc = run_cmd(L"ipconfig /flushdns");
        if (rc == 0) ui::ok("DNS-кэш сброшен (ipconfig /flushdns).");
        else ui::warn("Не удалось сбросить DNS-кэш (код " + std::to_string(rc) + ").");
    }

    print_disk_free(L"C:\\");
    return 0;
}
