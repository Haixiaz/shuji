#include <winsock2.h>
#include <ws2tcpip.h>
#include "lb_internal.hpp"

namespace shuji {
using namespace lb_detail;

namespace {
std::vector<std::filesystem::path> plugin_mirror_roots() {
    return {
        resolve_dsh_root() / L".agents" / L"plugins",
        (resolve_gemini_root() / L"config\\plugins").wstring(),
        std::filesystem::path(utf8_to_wide(get_env_utf8(L"USERPROFILE"))) / L".gemini" / L"config" / L"plugins"
    };
}
} // namespace

Json LiveBridge::list_local_plugins() {
    auto roots = plugin_mirror_roots();
    std::filesystem::path primary = std::filesystem::exists(roots[0]) ? roots[0] : roots[2];

    // Query live MCP server states & exact tool counts from AGY LS
    std::map<std::string, int> live_tools;
    std::map<std::string, std::string> live_status;
    AgyLsEndpoint ep = discover_agy_ls();
    if (ep.found) {
        auto mr = winhttp_post_json(L"127.0.0.1", ep.http_port,
            L"/exa.language_server_pb.LanguageServerService/GetMcpServerStates",
            Json::object(), make_agy_headers(ep), 2500);
        if (mr.ok && mr.json.at_or_null("states").is_array()) {
            for (const auto& st : mr.json.at_or_null("states").as_array()) {
                const auto& spec = st.at_or_null("spec");
                std::string pname = spec.get_str("pluginName");
                std::string sname = spec.get_str("serverName");
                if (pname.empty() && !sname.empty()) {
                    size_t u = sname.find('_');
                    pname = (u != std::string::npos) ? sname.substr(0, u) : sname;
                }
                int tc = st.at_or_null("tools").is_array() ? static_cast<int>(st.at_or_null("tools").as_array().size()) : 0;
                std::string raw = st.get_str("status");
                const std::string pfx = "MCP_SERVER_STATUS_";
                if (raw.rfind(pfx, 0) == 0) raw = raw.substr(pfx.size());
                if (!pname.empty()) {
                    live_tools[pname] += tc;
                    live_status[pname] = raw.empty() ? "UNKNOWN" : raw;
                }
            }
        }
    }

    Json list = Json::array();
    std::error_code ec;
    if (!std::filesystem::exists(primary, ec)) return list;

    for (const auto& ent : std::filesystem::directory_iterator(primary, ec)) {
        if (!ent.is_directory()) continue;
        auto pj_path = ent.path() / L"plugin.json";
        if (!std::filesystem::exists(pj_path, ec)) continue;

        std::string dir = wide_to_utf8(ent.path().filename().wstring());
        Json pj = Json::parse_or_null(read_text_file(pj_path, 65536));
        if (!pj.is_object()) continue;

        // Check 3-mirror SHA-256 parity on plugin.json & mcp_config.json
        bool mirrors_ok = true;
        std::string h_pj = sha256_file_hex(pj_path);
        auto mcp_p = ent.path() / L"mcp_config.json";
        bool has_mcp = std::filesystem::exists(mcp_p, ec);
        std::string h_mcp = has_mcp ? sha256_file_hex(mcp_p) : "";

        for (size_t i = 1; i < roots.size(); ++i) {
            if (!std::filesystem::exists(roots[i], ec)) continue;
            auto mpj = roots[i] / utf8_to_wide(dir) / L"plugin.json";
            if (!std::filesystem::exists(mpj, ec) || sha256_file_hex(mpj) != h_pj) {
                mirrors_ok = false; break;
            }
            if (has_mcp) {
                auto mmcp = roots[i] / utf8_to_wide(dir) / L"mcp_config.json";
                if (!std::filesystem::exists(mmcp, ec) || sha256_file_hex(mmcp) != h_mcp) {
                    mirrors_ok = false; break;
                }
            }
        }

        Json item = Json::object();
        item["dir"] = dir;
        item["name"] = pj.get_str("displayName", pj.get_str("name", dir));
        item["version"] = pj.get_str("version", "1.0.0");
        item["description"] = utf8_truncate(pj.get_str("description"), 96);
        item["disabled"] = pj.get_bool("disabled", false);
        item["has_hooks"] = std::filesystem::exists(ent.path() / L"hooks.json", ec);
        item["has_mcp"] = has_mcp;
        item["tool_count"] = live_tools.count(dir) ? live_tools[dir] : 0;
        item["mcp_status"] = live_status.count(dir) ? live_status[dir] : (has_mcp ? "READY" : "SKILL");
        item["mirror_synced"] = mirrors_ok;
        item["fs_path"] = wide_to_utf8(ent.path().wstring());
        item["protected"] = (dir == "shuji" || dir == "my-plugins-panel");
        list.push_back(std::move(item));
    }
    return list;
}

Json LiveBridge::toggle_local_plugin(const std::string& dir_name, bool enable) {
    Json out = Json::object();
    if (dir_name.empty() || dir_name == "shuji" || dir_name == "my-plugins-panel") {
        out["ok"] = false;
        out["error"] = "核心枢机/插件管理面板受保护，不可在此禁用";
        return out;
    }
    auto roots = plugin_mirror_roots();
    int updated = 0;
    std::error_code ec;
    for (const auto& r : roots) {
        auto pjp = r / utf8_to_wide(dir_name) / L"plugin.json";
        if (!std::filesystem::exists(pjp, ec)) continue;
        Json pj = Json::parse_or_null(read_text_file(pjp, 65536));
        if (!pj.is_object()) continue;
        pj["disabled"] = !enable;
        if (write_text_file(pjp, pj.dump() + "\n")) ++updated;
    }
    // Notify AGY LS if online
    AgyLsEndpoint ep = discover_agy_ls();
    if (ep.found) {
        auto mcp_p = roots[0] / utf8_to_wide(dir_name) / L"mcp_config.json";
        if (std::filesystem::exists(mcp_p, ec)) {
            Json mc = Json::parse_or_null(read_text_file(mcp_p, 65536));
            if (mc.at_or_null("mcpServers").is_object()) {
                for (const auto& [sname, _] : mc.at_or_null("mcpServers").as_object()) {
                    Json req = Json::object();
                    req["serverName"] = dir_name + "_" + sname;
                    winhttp_post_json(L"127.0.0.1", ep.http_port,
                        L"/exa.language_server_pb.LanguageServerService/RefreshMcpServers",
                        req, make_agy_headers(ep), 2500);
                }
            }
        }
    }
    out["ok"] = (updated > 0);
    out["dir"] = dir_name;
    out["enabled"] = enable;
    out["mirrors_updated"] = updated;
    return out;
}

Json LiveBridge::sync_plugin_mirrors(const std::string& dir_name) {
    auto roots = plugin_mirror_roots();
    std::error_code ec;
    int synced_files = 0;
    std::vector<std::string> dirs;
    if (!dir_name.empty()) {
        dirs.push_back(dir_name);
    } else if (std::filesystem::exists(roots[0], ec)) {
        for (const auto& ent : std::filesystem::directory_iterator(roots[0], ec)) {
            if (ent.is_directory() && std::filesystem::exists(ent.path() / L"plugin.json", ec)) {
                std::string d = wide_to_utf8(ent.path().filename().wstring());
                if (d == "cross-platform-bridge") continue; // preserve standalone cross-platform-bridge
                dirs.push_back(d);
            }
        }
    }
    for (const auto& d : dirs) {
        auto src_dir = roots[0] / utf8_to_wide(d);
        if (!std::filesystem::exists(src_dir, ec)) continue;
        for (size_t i = 1; i < roots.size(); ++i) {
            if (!std::filesystem::exists(roots[i], ec)) continue;
            auto dst_dir = roots[i] / utf8_to_wide(d);
            std::filesystem::create_directories(dst_dir, ec);
            for (const auto& f : std::filesystem::recursive_directory_iterator(src_dir, ec)) {
                if (!f.is_regular_file()) continue;
                auto rel = std::filesystem::relative(f.path(), src_dir, ec);
                auto dst = dst_dir / rel;
                std::filesystem::create_directories(dst.parent_path(), ec);
                if (!std::filesystem::exists(dst, ec) || sha256_file_hex(dst) != sha256_file_hex(f.path())) {
                    std::filesystem::copy_file(f.path(), dst, std::filesystem::copy_options::overwrite_existing, ec);
                    if (!ec) ++synced_files;
                }
            }
        }
    }
    Json out = Json::object();
    out["ok"] = true;
    out["synced_files"] = synced_files;
    out["dirs_checked"] = static_cast<int>(dirs.size());
    return out;
}

} // namespace shuji
