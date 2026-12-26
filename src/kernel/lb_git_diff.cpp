#include <winsock2.h>
#include <ws2tcpip.h>
#include "lb_internal.hpp"
#include "gatekeeper.hpp"
#include <mutex>
#include <unordered_map>

namespace shuji {

using namespace lb_detail;

namespace {

struct RepoDiffCacheEntry {
    std::string git_stamp;
    int64_t cached_ms = 0;
    int max_lines = 0;
    Json payload;
};

std::mutex g_repo_diff_mu;
std::unordered_map<std::string, RepoDiffCacheEntry> g_repo_diff_cache;

int64_t file_mtime_ns(const std::filesystem::path& p) {
    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (!GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &fad)) return 0;
    ULARGE_INTEGER u{};
    u.LowPart = fad.ftLastWriteTime.dwLowDateTime;
    u.HighPart = fad.ftLastWriteTime.dwHighDateTime;
    return static_cast<int64_t>(u.QuadPart);
}

std::filesystem::path resolve_real_git_dir(const std::filesystem::path& wdir) {
    auto dot_git = wdir / L".git";
    std::error_code ec;
    if (std::filesystem::is_directory(dot_git, ec)) return dot_git;
    if (std::filesystem::is_regular_file(dot_git, ec)) {
        std::string txt = trim_ws(read_text_file(dot_git, 4096));
        const std::string pfx = "gitdir:";
        if (to_lower_ascii(txt.substr(0, std::min<size_t>(txt.size(), pfx.size()))) == pfx) {
            std::string rel = trim_ws(txt.substr(pfx.size()));
            std::filesystem::path gp = utf8_to_wide(rel);
            if (gp.is_relative()) gp = wdir / gp;
            return gp;
        }
    }
    return {};
}

// Lightweight stamp of .git/index + HEAD + packed-refs + refs/heads to avoid spawning git.exe every 15s 
std::string compute_git_meta_stamp(const std::filesystem::path& wdir) {
    auto gdir = resolve_real_git_dir(wdir);
    if (gdir.empty()) return {};
    int64_t t_idx = file_mtime_ns(gdir / L"index");
    int64_t t_head = file_mtime_ns(gdir / L"HEAD");
    int64_t t_pack = file_mtime_ns(gdir / L"packed-refs");
    int64_t t_refs = file_mtime_ns(gdir / L"refs" / L"heads");
    int64_t t_dir = file_mtime_ns(wdir);
    return std::to_string(t_idx) + ":" + std::to_string(t_head) + ":" +
           std::to_string(t_pack) + ":" + std::to_string(t_refs) + ":" + std::to_string(t_dir);
}

} // namespace

// First-class non-Git Folder Workspace + Multi-file Git Diff with mtime/60s cache (0 git.exe storm on idle!)
Json LiveBridge::read_repo_diff(const std::string& repo_dir, int max_lines_per_file) {
    Json out = Json::object();
    out["ok"] = false;
    out["repo_dir"] = repo_dir;
    std::wstring wdir_s = utf8_to_wide(repo_dir);
    std::filesystem::path wdir(wdir_s);
    std::error_code ec;
    if (repo_dir.empty() || !std::filesystem::exists(wdir, ec)) {
        out["error"] = "workspace directory not found";
        return out;
    }

    const int64_t now = now_epoch_ms();
    const bool is_git = Gatekeeper::is_git_worktree(repo_dir);
    const std::string stamp = is_git ? compute_git_meta_stamp(wdir)
                                     : ("folder:" + std::to_string(file_mtime_ns(wdir)));
    const std::string cache_key = to_lower_ascii(repo_dir);
    {
        std::lock_guard<std::mutex> lk(g_repo_diff_mu);
        auto it = g_repo_diff_cache.find(cache_key);
        if (it != g_repo_diff_cache.end() &&
            it->second.git_stamp == stamp &&
            it->second.max_lines >= max_lines_per_file &&
            (now - it->second.cached_ms) < 60000LL) {
            return it->second.payload;
        }
    }

    if (!is_git) {
        int asset_count = 0;
        std::string newest_name;
        std::filesystem::file_time_type newest_mt{};
        bool has_newest = false;
        for (auto it = std::filesystem::recursive_directory_iterator(
                 wdir, std::filesystem::directory_options::skip_permission_denied, ec);
             it != std::filesystem::recursive_directory_iterator(); ++it) {
            if (it.depth() > 2) { it.disable_recursion_pending(); continue; }
            std::wstring fn = it->path().filename().wstring();
            if (!fn.empty() && fn[0] == L'.') {
                if (it->is_directory(ec)) it.disable_recursion_pending();
                continue;
            }
            if (it->is_regular_file(ec)) {
                ++asset_count;
                auto mt = it->last_write_time(ec);
                if (!has_newest || mt > newest_mt) {
                    has_newest = true;
                    newest_mt = mt;
                    newest_name = wide_to_utf8(fn);
                }
            }
        }
        std::string folder_name = wide_to_utf8(wdir.filename().wstring());
        std::string summary = "Folder Workspace · " + folder_name + " · " + std::to_string(asset_count) + " 项资产";
        if (!newest_name.empty()) summary += " · 最新 " + utf8_truncate(newest_name, 28);

        out["ok"] = true;
        out["is_git"] = false;
        out["workspace_kind"] = "folder";
        out["asset_count"] = asset_count;
        out["latest_asset"] = newest_name;
        out["folder_summary"] = summary;
        out["files"] = Json::array();
        out["lines"] = Json::array();

        std::lock_guard<std::mutex> lk(g_repo_diff_mu);
        g_repo_diff_cache[cache_key] = { stamp, now, max_lines_per_file, out };
        return out;
    }

    std::wstring git = quote_arg_w(resolve_git_exe());
    auto head_r = run_headless_process(git + L" --no-optional-locks rev-parse --short HEAD", wdir_s, 6000, false);
    std::string head = trim_ws(head_r.stdout_str);
    auto tree_r = run_headless_process(git + L" --no-optional-locks rev-parse HEAD^{tree}", wdir_s, 6000, false);
    std::string tree_hash = trim_ws(tree_r.stdout_str);
    auto stat_r = run_headless_process(git + L" --no-optional-locks status --short", wdir_s, 6000, false);

    auto diff_r = run_headless_process(git + L" --no-optional-locks diff --no-color --unified=3 HEAD", wdir_s, 10000, false);
    std::string diff_txt = diff_r.stdout_str;
    bool from_head = false;
    if (trim_ws(diff_txt).empty()) {
        auto show_r = run_headless_process(git + L" --no-optional-locks show --no-color --unified=3 --format= -1 HEAD", wdir_s, 10000, false);
        diff_txt = show_r.stdout_str;
        from_head = true;
    }

    struct FileBucket {
        std::string file;
        int add = 0;
        int del = 0;
        Json lines = Json::array();
    };
    std::vector<FileBucket> buckets;
    std::istringstream iss(diff_txt);
    std::string ln;
    int old_ln = 0, new_ln = 0;
    bool in_hunk = false;
    int line_cap = std::max(60, max_lines_per_file);

    while (std::getline(iss, ln)) {
        if (!ln.empty() && ln.back() == '\r') ln.pop_back();
        if (ln.rfind("+++ b/", 0) == 0) {
            buckets.push_back({ ln.substr(6), 0, 0, Json::array() });
            in_hunk = false;
            continue;
        }
        if (ln.rfind("@@ ", 0) == 0) {
            int oa = 0, ob = 0, na = 0, nb = 0;
            if (sscanf_s(ln.c_str(), "@@ -%d,%d +%d,%d @@", &oa, &ob, &na, &nb) >= 3 ||
                sscanf_s(ln.c_str(), "@@ -%d +%d,%d @@", &oa, &na, &nb) >= 2 ||
                sscanf_s(ln.c_str(), "@@ -%d,%d +%d @@", &oa, &ob, &na) >= 2 ||
                sscanf_s(ln.c_str(), "@@ -%d +%d @@", &oa, &na) >= 2) {
                old_ln = oa;
                new_ln = na;
                in_hunk = true;
            }
            continue;
        }
        if (!in_hunk || buckets.empty() || ln.empty()) continue;
        char prefix = ln[0];
        if (prefix != '+' && prefix != '-' && prefix != ' ') continue;
        if (ln.rfind("+++", 0) == 0 || ln.rfind("---", 0) == 0) continue;

        auto& bk = buckets.back();
        if (prefix == '+') ++bk.add;
        else if (prefix == '-') ++bk.del;
        if (static_cast<int>(bk.lines.as_array().size()) >= line_cap) continue;

        Json dl = Json::object();
        if (prefix == '+') {
            dl["ln"] = new_ln++;
            dl["type"] = "add";
            dl["code"] = utf8_truncate(ln.substr(1), 180);
        } else if (prefix == '-') {
            dl["ln"] = old_ln++;
            dl["type"] = "del";
            dl["code"] = utf8_truncate(ln.substr(1), 180);
        } else {
            dl["ln"] = new_ln++;
            ++old_ln;
            dl["type"] = "ctx";
            dl["code"] = utf8_truncate(ln.substr(1), 180);
        }
        bk.lines.push_back(std::move(dl));
    }

    int dirty_files = 0;
    {
        std::istringstream sis(stat_r.stdout_str);
        std::string sl;
        while (std::getline(sis, sl)) if (!trim_ws(sl).empty()) ++dirty_files;
    }

    Json files_arr = Json::array();
    for (auto& bk : buckets) {
        if (bk.lines.as_array().empty()) continue;
        Json fobj = Json::object();
        fobj["file"] = bk.file;
        fobj["add"] = bk.add;
        fobj["del"] = bk.del;
        fobj["lines"] = bk.lines;
        files_arr.push_back(std::move(fobj));
    }

    out["ok"] = !head.empty();
    out["is_git"] = true;
    out["workspace_kind"] = "git";
    out["head"] = head;
    out["tree_hash"] = tree_hash.substr(0, std::min<size_t>(tree_hash.size(), 12));
    out["dirty_files"] = dirty_files;
    out["from_head"] = from_head;
    out["file_count"] = static_cast<int>(files_arr.as_array().size());
    if (!files_arr.as_array().empty()) {
        out["file"] = files_arr.as_array()[0].get_str("file");
        out["lines"] = files_arr.as_array()[0].at_or_null("lines");
    } else {
        out["file"] = "(工作区干净 · HEAD " + head + ")";
        out["lines"] = Json::array();
    }
    out["files"] = std::move(files_arr);

    std::lock_guard<std::mutex> lk(g_repo_diff_mu);
    g_repo_diff_cache[cache_key] = { stamp, now, max_lines_per_file, out };
    return out;
}

} // namespace shuji
