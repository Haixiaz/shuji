// Pure Windows Native Uninstaller for ShuJi v1.3.1 (shuji-uninstall.exe)
// Supports interactive confirmation or silent CLI (`--silent [--purge-data] [--no-self-delete]`).
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <tlhelp32.h>
#include <filesystem>
#include <string>
#include <vector>
#include "../src/common/win_str_fs.hpp"

namespace {

using shuji::get_env_utf8;
using shuji::utf8_to_wide;
using shuji::wide_to_utf8;

void terminate_processes_under(const std::filesystem::path& install_root) {
    std::wstring root_lo = shuji::utf8_to_wide(shuji::to_lower_ascii(wide_to_utf8(install_root.wstring())));
    DWORD self_pid = GetCurrentProcessId();
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return;

    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            if (pe.th32ProcessID == self_pid || pe.th32ProcessID <= 4) continue;
            std::wstring exe_name = pe.szExeFile;
            std::string lo_name = shuji::to_lower_ascii(wide_to_utf8(exe_name));
            if (lo_name != "shujid.exe" && lo_name != "shuji-studio.exe" && lo_name != "shuji-tide.exe") continue;

            HANDLE hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pe.th32ProcessID);
            if (!hp) continue;
            wchar_t full_path[MAX_PATH * 2] = {};
            DWORD sz = MAX_PATH * 2;
            bool match = false;
            if (QueryFullProcessImageNameW(hp, 0, full_path, &sz)) {
                std::wstring p_lo = utf8_to_wide(shuji::to_lower_ascii(wide_to_utf8(full_path)));
                if (p_lo.find(root_lo) == 0) match = true;
            }
            if (match) {
                TerminateProcess(hp, 0);
                WaitForSingleObject(hp, 1500);
            }
            CloseHandle(hp);
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
}

void remove_shortcuts_and_registry(const std::filesystem::path& install_root) {
    // Only remove HKCU Uninstall entry if its InstallLocation matches our install_root
    HKEY hKey = nullptr;
    const wchar_t* reg_sub = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\ShuJi";
    if (RegOpenKeyExW(HKEY_CURRENT_USER, reg_sub, 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        wchar_t loc[MAX_PATH * 2] = {};
        DWORD sz = sizeof(loc), type = 0;
        bool match = true;
        if (RegQueryValueExW(hKey, L"InstallLocation", nullptr, &type, reinterpret_cast<LPBYTE>(loc), &sz) == ERROR_SUCCESS) {
            std::string a = shuji::to_lower_ascii(wide_to_utf8(loc));
            std::string b = shuji::to_lower_ascii(wide_to_utf8(install_root.wstring()));
            while (!a.empty() && a.back() == '\\') a.pop_back();
            while (!b.empty() && b.back() == '\\') b.pop_back();
            match = (a == b);
        }
        RegCloseKey(hKey);
        if (match) {
            RegDeleteKeyW(HKEY_CURRENT_USER, reg_sub);
            wchar_t desk[MAX_PATH] = {}, smenu[MAX_PATH] = {};
            if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_DESKTOPDIRECTORY, nullptr, 0, desk))) {
                std::error_code ec;
                std::filesystem::remove(std::filesystem::path(desk) / L"枢机 · 星弧海澜.lnk", ec);
            }
            if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PROGRAMS, nullptr, 0, smenu))) {
                std::error_code ec;
                std::filesystem::remove_all(std::filesystem::path(smenu) / L"ShuJi (枢机)", ec);
            }
        }
    }
}

void remove_files_except_self(const std::filesystem::path& install_root, const std::filesystem::path& self_exe, bool purge_data) {
    std::error_code ec;
    if (!std::filesystem::exists(install_root, ec)) return;
    std::wstring self_lo = utf8_to_wide(shuji::to_lower_ascii(wide_to_utf8(self_exe.wstring())));
    std::wstring state_lo = utf8_to_wide(shuji::to_lower_ascii(wide_to_utf8((install_root / L"state").wstring())));

    std::vector<std::filesystem::path> dirs;
    for (auto it = std::filesystem::recursive_directory_iterator(install_root, ec);
         it != std::filesystem::recursive_directory_iterator(); ++it) {
        std::wstring cur_lo = utf8_to_wide(shuji::to_lower_ascii(wide_to_utf8(it->path().wstring())));
        if (!purge_data && cur_lo.find(state_lo) == 0) {
            if (it->is_directory(ec)) it.disable_recursion_pending();
            continue;
        }
        if (it->is_directory(ec)) {
            dirs.push_back(it->path());
        } else if (cur_lo != self_lo) {
            SetFileAttributesW(it->path().c_str(), FILE_ATTRIBUTE_NORMAL);
            std::filesystem::remove(it->path(), ec);
        }
    }
    std::sort(dirs.begin(), dirs.end(), [](const auto& a, const auto& b) {
        return a.wstring().size() > b.wstring().size();
    });
    for (const auto& d : dirs) {
        std::filesystem::remove(d, ec);
    }
}

void schedule_self_cleanup(const std::filesystem::path& install_root) {
    std::wstring cmd = L"cmd.exe /c \"ping 127.0.0.1 -n 2 >nul & rmdir /s /q \"" + install_root.wstring() + L"\"\"";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> buf(cmd.begin(), cmd.end());
    buf.push_back(L'\0');
    if (CreateProcessW(nullptr, buf.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, L"C:\\Windows\\System32", &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
}

} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    bool silent = false;
    bool purge_data = false;
    bool no_self_delete = false;
    std::wstring custom_dir;

    for (int i = 1; i < argc; ++i) {
        std::wstring a = argv[i];
        if (a == L"--silent" || a == L"/S") silent = true;
        else if (a == L"--purge-data") purge_data = true;
        else if (a == L"--no-self-delete") no_self_delete = true;
        else if (a == L"--dir" && i + 1 < argc) custom_dir = argv[++i];
    }
    if (argv) LocalFree(argv);

    wchar_t self_buf[MAX_PATH * 2] = {};
    GetModuleFileNameW(nullptr, self_buf, MAX_PATH * 2);
    std::filesystem::path self_exe(self_buf);
    std::filesystem::path install_root = !custom_dir.empty()
        ? std::filesystem::path(custom_dir)
        : ((self_exe.parent_path().filename() == L"bin") ? self_exe.parent_path().parent_path() : self_exe.parent_path());

    if (!silent) {
        const bool en = (GetUserDefaultUILanguage() != 0x0804);
        std::wstring msg = en
            ? (L"Uninstall ShuJi Native Workstation v1.3.1?\n\nDirectory: " + install_root.wstring() + L"\n\nYour state/ folder will be preserved by default.")
            : (L"确定要从本机卸载「枢机 · 星弧海澜 (ShuJi v1.3.1)」吗？\n\n安装目录：" + install_root.wstring() + L"\n\n点击「是」继续卸载（默认保留 state 用户状态数据目录）。");
        if (MessageBoxW(nullptr, msg.c_str(), en ? L"Uninstall ShuJi v1.3.1" : L"卸载 枢机 (ShuJi Native Workstation)", MB_ICONQUESTION | MB_YESNO) != IDYES) {
            return 0;
        }
    }

    terminate_processes_under(install_root);
    remove_shortcuts_and_registry(install_root);
    remove_files_except_self(install_root, self_exe, purge_data);

    if (purge_data) {
        std::string la = get_env_utf8(L"LOCALAPPDATA");
        if (!la.empty()) {
            std::error_code ec;
            std::filesystem::remove_all(std::filesystem::path(utf8_to_wide(la)) / L"ShuJi", ec);
        }
    }

    if (!no_self_delete) {
        schedule_self_cleanup(install_root);
    }

    if (!silent) {
        const bool en = (GetUserDefaultUILanguage() != 0x0804);
        MessageBoxW(nullptr, en ? L"ShuJi v1.3.1 has been uninstalled." : L"枢机 (ShuJi v1.3.1) 已完成卸载。",
                    en ? L"Uninstall Complete" : L"卸载完成", MB_ICONINFORMATION | MB_OK);
    }
    return 0;
}
