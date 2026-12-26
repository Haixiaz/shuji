#pragma once
// Core Offline Payload Verification, Zstd Extraction, Shortcut & Registry Engine for ShuJi Setup v1.2.0
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <wrl/client.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "../src/common/win_crypto.hpp"
#include "../src/common/win_str_fs.hpp"
#include "zstd.h"
#include "payload_embedded.hpp"

namespace shuji::setup_engine {

using Microsoft::WRL::ComPtr;
using shuji::get_env_utf8;
using shuji::utf8_to_wide;
using shuji::wide_to_utf8;
using shuji::write_text_file;

struct InstallOptions {
    std::filesystem::path install_dir;
    bool agree_license = true;
    bool create_shortcuts = true;
    bool register_registry = true;
    bool register_plugin = false;
    bool portable_mode = false;
};

inline void stop_existing_in_dir(const std::filesystem::path& root) {
    std::wstring root_lo = utf8_to_wide(shuji::to_lower_ascii(wide_to_utf8(root.wstring())));
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32W pe{}; pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            if (pe.th32ProcessID == GetCurrentProcessId() || pe.th32ProcessID <= 4) continue;
            std::string nm = shuji::to_lower_ascii(wide_to_utf8(pe.szExeFile));
            if (nm != "shujid.exe" && nm != "shuji-studio.exe" && nm != "shuji-tide.exe") continue;
            HANDLE hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pe.th32ProcessID);
            if (!hp) continue;
            wchar_t img[MAX_PATH * 2] = {}; DWORD sz = MAX_PATH * 2;
            if (QueryFullProcessImageNameW(hp, 0, img, &sz)) {
                std::wstring ilo = utf8_to_wide(shuji::to_lower_ascii(wide_to_utf8(img)));
                if (ilo.find(root_lo) == 0) { TerminateProcess(hp, 0); WaitForSingleObject(hp, 1500); }
            }
            CloseHandle(hp);
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
}

inline bool create_shell_shortcut(const std::filesystem::path& lnk_path, const std::filesystem::path& target_exe,
                                  const std::filesystem::path& work_dir, const std::filesystem::path& icon_path, const wchar_t* desc) {
    std::error_code ec;
    std::filesystem::create_directories(lnk_path.parent_path(), ec);
    ComPtr<IShellLinkW> sl;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&sl)))) return false;
    sl->SetPath(target_exe.c_str());
    sl->SetWorkingDirectory(work_dir.c_str());
    sl->SetIconLocation(icon_path.c_str(), 0);
    sl->SetDescription(desc);
    ComPtr<IPersistFile> pf;
    if (FAILED(sl.As(&pf))) return false;
    return SUCCEEDED(pf->Save(lnk_path.c_str(), TRUE));
}

inline void write_uninstall_registry(const std::filesystem::path& install_dir) {
    HKEY hKey = nullptr;
    const wchar_t* sub = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\ShuJi";
    if (RegCreateKeyExW(HKEY_CURRENT_USER, sub, 0, nullptr, 0, KEY_WRITE, nullptr, &hKey, nullptr) != ERROR_SUCCESS) return;
    auto set_sz = [&](const wchar_t* name, const std::wstring& v) {
        RegSetValueExW(hKey, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(v.c_str()), static_cast<DWORD>((v.size() + 1) * sizeof(wchar_t)));
    };
    auto set_dw = [&](const wchar_t* name, DWORD v) {
        RegSetValueExW(hKey, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&v), sizeof(DWORD));
    };
    set_sz(L"DisplayName", L"枢机 · 星弧海澜 (ShuJi Native Workstation)");
    set_sz(L"DisplayVersion", L"1.2.0");
    set_sz(L"Publisher", L"Haixiaz");
    set_sz(L"URLInfoAbout", L"https://github.com/Haixiaz/shuji");
    set_sz(L"InstallLocation", install_dir.wstring());
    set_sz(L"DisplayIcon", (install_dir / L"res\\shuji.ico").wstring());
    set_sz(L"UninstallString", L"\"" + (install_dir / L"bin\\shuji-uninstall.exe").wstring() + L"\"");
    set_sz(L"QuietUninstallString", L"\"" + (install_dir / L"bin\\shuji-uninstall.exe").wstring() + L"\" --silent");
    set_dw(L"NoModify", 1);
    set_dw(L"NoRepair", 1);
    set_dw(L"EstimatedSize", shuji::installer_payload::kEstimatedInstallKb);
    RegCloseKey(hKey);
}

inline std::filesystem::path resolve_default_install_dir() {
    if (GetDriveTypeW(L"D:\\") == DRIVE_FIXED) {
        return std::filesystem::path(L"D:\\ShuJi");
    }
    for (wchar_t drv = L'E'; drv <= L'Z'; ++drv) {
        wchar_t root[4] = { drv, L':', L'\\', L'\0' };
        if (GetDriveTypeW(root) == DRIVE_FIXED) {
            return std::filesystem::path(root) / L"ShuJi";
        }
    }
    std::string la = get_env_utf8(L"LOCALAPPDATA");
    if (!la.empty()) {
        return std::filesystem::path(utf8_to_wide(la)) / L"Programs\\ShuJi";
    }
    return std::filesystem::path(L"C:\\ShuJi");
}

inline std::filesystem::path resolve_target_data_dir(const InstallOptions& opt) {
    std::string inst_lo = shuji::to_lower_ascii(wide_to_utf8(opt.install_dir.wstring()));
    bool in_program_files = (inst_lo.find(":\\program files") != std::string::npos);
    if (opt.portable_mode || !in_program_files) {
        return opt.install_dir;
    }
    if (GetDriveTypeW(L"D:\\") == DRIVE_FIXED) {
        return std::filesystem::path(L"D:\\ShuJi");
    }
    std::string la = get_env_utf8(L"LOCALAPPDATA");
    return !la.empty() ? (std::filesystem::path(utf8_to_wide(la)) / L"ShuJi") : opt.install_dir;
}

inline std::string replace_all(std::string s, const std::string& from, const std::string& to) {
    for (size_t p = 0; (p = s.find(from, p)) != std::string::npos; p += to.size()) s.replace(p, from.size(), to);
    return s;
}

inline bool perform_offline_install(const InstallOptions& opt, std::wstring* err_out, float* progress_out = nullptr) {
    auto set_p = [&](float v) { if (progress_out) *progress_out = v; };
    set_p(0.08f);

    std::vector<uint8_t> raw(shuji::installer_payload::kUncompressedSize);
    size_t dec = ZSTD_decompress(raw.data(), raw.size(),
                                 shuji::installer_payload::kCompressedData,
                                 shuji::installer_payload::kCompressedSize);
    if (ZSTD_isError(dec) || dec != raw.size()) {
        if (err_out) *err_out = L"离线载荷解压失败（Zstd 校验异常）。";
        return false;
    }
    set_p(0.24f);

    if (shuji::sha256_hex(raw.data(), raw.size()) != shuji::installer_payload::kPayloadSha256 ||
        raw.size() < 12 || std::memcmp(raw.data(), "SHUJIPAK", 8) != 0) {
        if (err_out) *err_out = L"离线载荷 SHA-256 完整性校验未通过。";
        return false;
    }
    set_p(0.35f);

    std::error_code ec;
    std::filesystem::create_directories(opt.install_dir, ec);
    stop_existing_in_dir(opt.install_dir);

    uint32_t count = 0;
    std::memcpy(&count, raw.data() + 8, 4);
    size_t off = 12;
    for (uint32_t i = 0; i < count; ++i) {
        if (off + 2 > raw.size()) { if (err_out) *err_out = L"归档目录损坏。"; return false; }
        uint16_t plen = 0; std::memcpy(&plen, raw.data() + off, 2); off += 2;
        if (off + plen + 4 > raw.size()) { if (err_out) *err_out = L"归档条目越界。"; return false; }
        std::string rel(reinterpret_cast<const char*>(raw.data() + off), plen); off += plen;
        uint32_t dlen = 0; std::memcpy(&dlen, raw.data() + off, 4); off += 4;
        if (off + dlen > raw.size()) { if (err_out) *err_out = L"归档文件载荷越界。"; return false; }

        auto dst = opt.install_dir / utf8_to_wide(rel);
        std::filesystem::create_directories(dst.parent_path(), ec);
        std::ofstream f(dst, std::ios::binary | std::ios::trunc);
        if (!f) { if (err_out) *err_out = L"无法写入目标文件：" + dst.wstring(); return false; }
        if (dlen > 0) f.write(reinterpret_cast<const char*>(raw.data() + off), dlen);
        f.close();
        off += dlen;
        set_p(0.35f + 0.45f * (static_cast<float>(i + 1) / std::max(1u, count)));
    }

    if (opt.portable_mode) write_text_file(opt.install_dir / L"portable.flag", "portable=1\n");
    std::filesystem::path data_dir = resolve_target_data_dir(opt);
    std::filesystem::create_directories(data_dir / L"state", ec);
    std::filesystem::create_directories(data_dir / L".cache\\tmp", ec);

    auto fwd = [](std::string s) { for (char& c : s) if (c == '\\') c = '/'; return s; };
    std::string inst_fwd = fwd(wide_to_utf8(opt.install_dir.wstring()));
    std::string data_fwd = fwd(wide_to_utf8(data_dir.wstring()));

    std::string mcp_t = shuji::read_text_file(opt.install_dir / L"plugin\\mcp_config.template.json");
    std::string hk_t  = shuji::read_text_file(opt.install_dir / L"plugin\\hooks.template.json");
    write_text_file(opt.install_dir / L"plugin\\mcp_config.json",
                    replace_all(replace_all(mcp_t, "{{SHUJI_INSTALL_DIR}}", inst_fwd), "{{SHUJI_DATA_DIR}}", data_fwd));
    write_text_file(opt.install_dir / L"plugin\\hooks.json",
                    replace_all(hk_t, "{{SHUJI_INSTALL_DIR}}", inst_fwd));

    {
        auto shujid_exe = opt.install_dir / L"bin\\shujid.exe";
        auto skill_out  = opt.install_dir / L"plugin\\skills\\shuji\\SKILL.md";
        std::filesystem::create_directories(skill_out.parent_path(), ec);
        SECURITY_ATTRIBUTES sa{ sizeof(sa), nullptr, TRUE };
        HANDLE hR = nullptr, hW = nullptr;
        if (CreatePipe(&hR, &hW, &sa, 0)) {
            SetHandleInformation(hR, HANDLE_FLAG_INHERIT, 0);
            STARTUPINFOW si{}; si.cb = sizeof(si);
            si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
            si.hStdOutput = hW; si.hStdError = hW; si.wShowWindow = SW_HIDE;
            PROCESS_INFORMATION pi{};
            std::wstring cmd = L"\"" + shujid_exe.wstring() + L"\" --skill-doc";
            std::vector<wchar_t> cbuf(cmd.begin(), cmd.end()); cbuf.push_back(L'\0');
            if (CreateProcessW(nullptr, cbuf.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, opt.install_dir.c_str(), &si, &pi)) {
                CloseHandle(hW); hW = nullptr;
                std::string doc; char tmp[4096]; DWORD got = 0;
                while (ReadFile(hR, tmp, sizeof(tmp), &got, nullptr) && got > 0) doc.append(tmp, got);
                WaitForSingleObject(pi.hProcess, 3000);
                CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
                doc = replace_all(doc, "\r\n", "\n");
                if (!doc.empty()) write_text_file(skill_out, doc);
            }
            if (hW) CloseHandle(hW);
            CloseHandle(hR);
        }
    }
    set_p(0.90f);

    if (opt.register_plugin) {
        std::string up = get_env_utf8(L"USERPROFILE");
        if (!up.empty()) {
            auto dst_plug = std::filesystem::path(utf8_to_wide(up)) / L".gemini\\config\\plugins\\shuji";
            std::filesystem::create_directories(dst_plug, ec);
            std::filesystem::copy(opt.install_dir / L"plugin", dst_plug,
                                  std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing, ec);
        }
    }
    if (opt.create_shortcuts) {
        auto studio_exe = opt.install_dir / L"bin\\shuji-studio.exe";
        auto unins_exe  = opt.install_dir / L"bin\\shuji-uninstall.exe";
        auto ico_p      = opt.install_dir / L"res\\shuji.ico";
        wchar_t desk[MAX_PATH] = {}, smenu[MAX_PATH] = {};
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_DESKTOPDIRECTORY, nullptr, 0, desk))) {
            create_shell_shortcut(std::filesystem::path(desk) / L"枢机 · 星弧海澜.lnk", studio_exe, opt.install_dir, ico_p, L"枢机 · 星弧海澜原生跨端协同指挥台");
        }
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PROGRAMS, nullptr, 0, smenu))) {
            auto dir = std::filesystem::path(smenu) / L"ShuJi (枢机)";
            create_shell_shortcut(dir / L"枢机 · 星弧海澜.lnk", studio_exe, opt.install_dir, ico_p, L"枢机 · 星弧海澜原生跨端协同指挥台");
            create_shell_shortcut(dir / L"卸载 枢机.lnk", unins_exe, opt.install_dir, ico_p, L"Uninstall ShuJi v1.2.0");
        }
    }
    if (opt.register_registry) write_uninstall_registry(opt.install_dir);
    set_p(1.0f);
    return true;
}

} // namespace shuji::setup_engine
