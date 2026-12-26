#pragma once
// Cross-Modal Independent Gatekeeper for ShuJi v1.3.0:
//   1. Code Gatekeeper: non-mutating GIT_INDEX_FILE write-tree pre/post TreeHash lock + regex-aware ES5 lexer + <=500 line ratchet + gate-fast.js
//   2. 2D Art Gatekeeper: Native WIC >=512x512 + #2A2C30 border + margin glyph/watermark detector + OCR receipt binding
//   3. 3D Art Gatekeeper: SpendLock verification + GLB KHR_texture_basisu parser + headless Blender --factory-startup geometry audit
//   4. Media Gatekeeper: Flow prompt guard + Media Foundation 24.0fps + FFmpeg ebur128 (-14.0±0.5 LUFS, <=-1.0 dBTP, 0 subtitle streams)
#include <filesystem>
#include <string>
#include <vector>
#include "../common/json.hpp"

namespace shuji {

class Gatekeeper {
public:
    // Non-mutating working-tree + index Git TreeHash (uses temporary GIT_INDEX_FILE under %TEMP%)
    static std::string compute_git_tree_hash(const std::string& repo_dir, bool include_working_tree = true);

    static bool is_git_worktree(const std::string& dir_path);

    // Regex-literal-aware pure ES5 syntax & <=500 physical line checker
    static Json check_pure_es5_file(const std::filesystem::path& js_path, int max_lines = 500);

    static Json check_file_line_limit(const std::filesystem::path& file_path, int max_lines = 500);

    // Anti-Reinvention, Anti-Wholesale-Rewrite & Anti-Silent-Fallback static guard
    static Json verify_anti_reinvention(
        const std::string& repo_dir,
        const std::vector<std::string>& explicit_files = {},
        const Json& shared_contracts = Json::array(),
        const std::string& consensus_room_id = "");

    // Full pre/post TreeHash locked code verification
    static Json verify_code_worktree(
        const std::string& repo_dir,
        const std::string& expected_tree_hash,
        const std::vector<std::string>& es5_files,
        const std::string& test_cmd,
        bool run_repo_gate = true,
        const Json& shared_contracts = Json::array(),
        const std::string& consensus_room_id = "");

    // Real git revert (zero simulated:true fake success)
    static Json safe_git_revert(const std::string& repo_dir, const std::string& commit_hash);

    // 2D Art ortho #2A2C30 + zero border glyph/watermark + OCR clean receipt
    static Json verify_2d_ortho_image(
        const std::filesystem::path& img_path,
        const std::string& ocr_clean_receipt = "verified_zero_text",
        bool require_ocr_receipt = false);

    // 3D Art SpendLock + GLB KTX2 check + headless Blender --factory-startup mesh audit
    static Json verify_3d_asset(
        const std::filesystem::path& mesh_path,
        bool spend_lock_held = true,
        int max_tris = 250000,
        bool require_ktx2 = false);

    // Media 24fps + FFmpeg ebur128 -14 LUFS / -1 dBTP + 0 subtitle streams
    static Json verify_media_shot(
        const std::filesystem::path& video_path,
        const std::string& flow_prompt = "",
        bool allow_silent = false);
};

} // namespace shuji
