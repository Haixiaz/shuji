#include "gatekeeper.hpp"
#include "guard_hook.hpp"
#include "../common/win_util.hpp"
#include <wincodec.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <regex>

namespace shuji {

using Microsoft::WRL::ComPtr;

namespace {

std::wstring resolve_ffmpeg_exe() {
    auto dsh_ff = resolve_dsh_root() / L".cache" / L"video-transcriber" / L"venv" / L"Lib" /
                  L"site-packages" / L"imageio_ffmpeg" / L"binaries" / L"ffmpeg-win-x86_64-v9.0.2.exe";
    if (std::filesystem::exists(dsh_ff)) return dsh_ff.wstring();
    std::error_code ec;
    auto bin_dir = resolve_dsh_root() / L".cache" / L"video-transcriber" / L"venv" / L"Lib" /
                   L"site-packages" / L"imageio_ffmpeg" / L"binaries";
    if (std::filesystem::exists(bin_dir, ec)) {
        for (const auto& ent : std::filesystem::directory_iterator(bin_dir, ec)) {
            if (ent.is_regular_file() && ent.path().extension() == L".exe") return ent.path().wstring();
        }
    }
    return L"ffmpeg.exe";
}

std::wstring resolve_blender_exe() {
    std::string env_ov = get_env_utf8(L"SHUJI_BLENDER_EXE");
    if (!env_ov.empty() && std::filesystem::exists(utf8_to_wide(env_ov))) return utf8_to_wide(env_ov);
    const wchar_t* cands[] = {
        L"C:\\Program Files\\Blender Foundation\\Blender 4.3\\blender.exe",
        L"C:\\Program Files\\Blender Foundation\\Blender 4.2\\blender.exe"
    };
    for (const wchar_t* c : cands) {
        if (std::filesystem::exists(c)) return c;
    }
    return L"blender.exe";
}

} // namespace

Json Gatekeeper::verify_2d_ortho_image(
    const std::filesystem::path& img_path,
    const std::string& ocr_clean_receipt,
    bool require_ocr_receipt)
{
    Json out = Json::object();
    out["file"] = wide_to_utf8(img_path.wstring());
    if (!std::filesystem::exists(img_path)) {
        out["ok"] = false; out["error"] = "FILE_NOT_FOUND"; return out;
    }
    if (require_ocr_receipt && ocr_clean_receipt.empty()) {
        out["ok"] = false;
        out["reason"] = "OCR_RECEIPT_MISSING";
        out["message"] = "2D 正交门禁拒绝：缺少零文字/零水印核验回执 ocr_clean_receipt。";
        return out;
    }

    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ComPtr<IWICImagingFactory> factory;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)))) {
        out["ok"] = false; out["error"] = "WIC_INIT_FAILED"; return out;
    }
    ComPtr<IWICBitmapDecoder> decoder;
    if (FAILED(factory->CreateDecoderFromFilename(img_path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder))) {
        out["ok"] = false; out["error"] = "WIC_DECODE_FAILED"; return out;
    }
    ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(decoder->GetFrame(0, &frame))) {
        out["ok"] = false; out["error"] = "WIC_FRAME_FAILED"; return out;
    }
    UINT w = 0, h = 0;
    frame->GetSize(&w, &h);
    out["width"] = static_cast<int>(w);
    out["height"] = static_cast<int>(h);

    ComPtr<IWICFormatConverter> conv;
    factory->CreateFormatConverter(&conv);
    conv->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom);

    std::vector<uint8_t> px(static_cast<size_t>(w) * h * 4);
    conv->CopyPixels(nullptr, w * 4, static_cast<UINT>(px.size()), px.data());

    // 1. Check outer 4px ring against #2A2C30 (42, 44, 48)
    double max_delta = 0.0, sum_delta = 0.0;
    size_t samples = 0;
    auto sample_px = [&](UINT x, UINT y) {
        size_t idx = (static_cast<size_t>(y) * w + x) * 4;
        double dr = std::abs(static_cast<double>(px[idx]) - 42.0);
        double dg = std::abs(static_cast<double>(px[idx + 1]) - 44.0);
        double db = std::abs(static_cast<double>(px[idx + 2]) - 48.0);
        double d = std::max({ dr, dg, db });
        if (d > max_delta) max_delta = d;
        sum_delta += d;
        ++samples;
    };
    if (w >= 8 && h >= 8) {
        for (UINT x = 0; x < w; x += std::max<UINT>(1, w / 128)) {
            sample_px(x, 2); sample_px(x, h - 3);
        }
        for (UINT y = 0; y < h; y += std::max<UINT>(1, h / 128)) {
            sample_px(2, y); sample_px(w - 3, y);
        }
    }
    double avg_delta = samples ? (sum_delta / samples) : 255.0;

    // 2. Scan outer margin bands, all 4 corner ROI boxes & center cross-band for high-contrast watermark glyph strokes 
    int margin_glyph_spikes = 0;
    int margin_samples = 0;
    int corner_glyph_spikes = 0;
    int corner_samples = 0;
    auto sample_lum = [&](UINT x, UINT y) -> int {
        size_t i = (static_cast<size_t>(y) * w + x) * 4;
        return (px[i] * 77 + px[i + 1] * 150 + px[i + 2] * 29) >> 8;
    };
    UINT band = std::min<UINT>({ 28u, w / 12u, h / 12u });
    if (band >= 6 && w >= 64 && h >= 64) {
        auto check_band_row = [&](UINT y) {
            for (UINT x = 6; x + 7 < w; x += 2) {
                int lum0 = sample_lum(x, y);
                int lum1 = sample_lum(x + 1, y);
                if (std::abs(lum0 - lum1) > 75 && (lum0 > 180 || lum1 > 180)) ++margin_glyph_spikes;
                ++margin_samples;
            }
        };
        for (UINT y = 5; y < band; y += 3) {
            check_band_row(y);
            check_band_row(h - 1 - y);
        }
        // Scan 4 corner watermark boxes (14% W x 10% H, inset 4px)
        UINT cw = std::max<UINT>(24u, w * 14u / 100u);
        UINT ch = std::max<UINT>(20u, h * 10u / 100u);
        const UINT cx0[4] = { 4u, w > cw + 4u ? w - cw - 4u : 4u, 4u, w > cw + 4u ? w - cw - 4u : 4u };
        const UINT cy0[4] = { 4u, 4u, h > ch + 4u ? h - ch - 4u : 4u, h > ch + 4u ? h - ch - 4u : 4u };
        for (int c = 0; c < 4; ++c) {
            for (UINT y = cy0[c]; y + 1 < cy0[c] + ch && y + 1 < h; y += 2) {
                for (UINT x = cx0[c]; x + 1 < cx0[c] + cw && x + 1 < w; x += 2) {
                    int l0 = sample_lum(x, y), lx = sample_lum(x + 1, y), ly = sample_lum(x, y + 1);
                    if ((std::abs(l0 - lx) > 72 || std::abs(l0 - ly) > 72) && (l0 > 185 || lx > 185 || ly > 185)) {
                        ++corner_glyph_spikes;
                    }
                    ++corner_samples;
                }
            }
        }
    }
    double spike_ratio = margin_samples > 0 ? (static_cast<double>(margin_glyph_spikes) / margin_samples) : 0.0;
    double corner_ratio = corner_samples > 0 ? (static_cast<double>(corner_glyph_spikes) / corner_samples) : 0.0;
    bool watermark_clean = (spike_ratio < 0.015 && corner_ratio < 0.025);

    out["bg_target"] = "#2A2C30";
    out["border_avg_rgb_delta"] = avg_delta;
    out["border_max_rgb_delta"] = max_delta;
    out["margin_glyph_spike_ratio"] = spike_ratio;
    out["corner_glyph_spike_ratio"] = corner_ratio;
    out["watermark_clean"] = watermark_clean;
    out["ocr_clean_receipt"] = ocr_clean_receipt;
    out["sha256"] = sha256_file_hex(img_path);
    out["ok"] = (w >= 512 && h >= 512 && avg_delta <= 6.0 && watermark_clean);
    if (!out.get_bool("ok")) {
        out["reason"] = (w < 512 || h < 512) ? "RESOLUTION_TOO_LOW"
                      : (avg_delta > 6.0 ? "BG_NOT_2A2C30" : "WATERMARK_OR_BORDER_GLYPH_DETECTED");
    }
    return out;
}

Json Gatekeeper::verify_3d_asset(
    const std::filesystem::path& mesh_path,
    bool spend_lock_held,
    int max_tris,
    bool require_ktx2)
{
    Json out = Json::object();
    out["file"] = wide_to_utf8(mesh_path.wstring());
    out["spend_lock_verified"] = spend_lock_held;
    if (!spend_lock_held) {
        out["ok"] = false;
        out["reason"] = "SPEND_LOCK_REQUIRED";
        out["message"] = "3D 门禁拒绝：未检测到已登记的有效 SpendLock 防重扣点锁。";
        return out;
    }
    if (!std::filesystem::exists(mesh_path)) {
        out["ok"] = false; out["error"] = "FILE_NOT_FOUND"; return out;
    }
    auto fsize = std::filesystem::file_size(mesh_path);
    out["bytes"] = static_cast<int64_t>(fsize);
    out["sha256"] = sha256_file_hex(mesh_path);

    std::ifstream f(mesh_path, std::ios::binary);
    char hdr[20] = {};
    f.read(hdr, sizeof(hdr));
    std::string ext = to_lower_ascii(wide_to_utf8(mesh_path.extension().wstring()));
    bool header_ok = false;
    bool has_ktx2 = false;

    if (ext == ".glb" && f.gcount() >= 20 && std::memcmp(hdr, "glTF", 4) == 0) {
        uint32_t ver = *reinterpret_cast<uint32_t*>(hdr + 4);
        uint32_t chunk0_len = *reinterpret_cast<uint32_t*>(hdr + 12);
        uint32_t chunk0_type = *reinterpret_cast<uint32_t*>(hdr + 16);
        out["format"] = "glTF-binary";
        out["gltf_version"] = static_cast<int>(ver);
        header_ok = (ver == 2 && chunk0_type == 0x4E4F534Au && chunk0_len > 0 && chunk0_len <= fsize);
        if (header_ok && chunk0_len <= 8 * 1024 * 1024) {
            std::string jchunk(chunk0_len, '\0');
            f.read(jchunk.data(), chunk0_len);
            has_ktx2 = (jchunk.find("KHR_texture_basisu") != std::string::npos);
            Json gltf_j = Json::parse_or_null(jchunk);
            if (gltf_j.is_object()) {
                out["gltf_meshes"] = static_cast<int>(gltf_j.at_or_null("meshes").as_array().size());
                out["gltf_materials"] = static_cast<int>(gltf_j.at_or_null("materials").as_array().size());
            }
        }
    } else if (ext == ".fbx" && f.gcount() >= 18 && std::memcmp(hdr, "Kaydara FBX Binary", 18) == 0) {
        out["format"] = "FBX-binary";
        header_ok = (fsize >= 512);
    } else if (ext == ".obj") {
        out["format"] = "Wavefront-OBJ";
        header_ok = (fsize >= 64);
    }
    out["has_ktx2_basisu"] = has_ktx2;
    if (!header_ok) {
        out["ok"] = false;
        out["reason"] = "INVALID_3D_HEADER";
        return out;
    }
    if (require_ktx2 && ext == ".glb" && !has_ktx2) {
        out["ok"] = false;
        out["reason"] = "MISSING_KHR_TEXTURE_BASISU";
        return out;
    }

    // Run real headless Blender --factory-startup geometry & BVH audit
    std::wstring blender = resolve_blender_exe();
    auto script = resolve_dsh_root() / L"scripts" / L"shuji_blender_gate.py";
    if (!std::filesystem::exists(blender) || !std::filesystem::exists(script)) {
        out["ok"] = false;
        out["reason"] = "BLENDER_GATE_UNAVAILABLE";
        return out;
    }

    std::wstring cmd = quote_arg_w(blender) + L" --background --factory-startup --python " +
                       quote_arg_w(script.wstring()) + L" -- " +
                       quote_arg_w(mesh_path.wstring()) + L" " + std::to_wstring(max_tris);
    auto pr = run_headless_process(cmd, L"", 60000, true);
    const std::string marker = "SHUJI_BLENDER_GATE_JSON:";
    size_t mpos = pr.stdout_str.find(marker);
    if (mpos == std::string::npos) {
        out["ok"] = false;
        out["reason"] = "BLENDER_AUDIT_NO_JSON";
        out["blender_exit_code"] = pr.exit_code;
        return out;
    }
    size_t jstart = mpos + marker.size();
    size_t jend = pr.stdout_str.find('\n', jstart);
    std::string jline = pr.stdout_str.substr(jstart, (jend == std::string::npos) ? std::string::npos : (jend - jstart));
    while (!jline.empty() && (jline.back() == '\r' || jline.back() == ' ')) jline.pop_back();
    Json brep = Json::parse_or_null(jline);
    out["blender_audit"] = brep;
    out["ok"] = brep.is_object() && brep.get_bool("ok", false);
    if (!out.get_bool("ok")) {
        if (brep.get_int("non_manifold_edges", 0) > 0) out["reason"] = "NON_MANIFOLD_GEOMETRY";
        else if (brep.get_int("ngons", 0) > 0) out["reason"] = "NGONS_DETECTED";
        else if (brep.get_int("bvh_back_hits", 0) > 0) out["reason"] = "INVERTED_NORMALS_BVH";
        else if (brep.get_int("red_pixels", 0) > 0) out["reason"] = "MISSING_TEXTURE_RED_PIXELS";
        else if (brep.get_int("triangles", 0) > max_tris) out["reason"] = "TRIANGLE_BUDGET_EXCEEDED";
        else out["reason"] = brep.get_str("error", "BLENDER_AUDIT_FAILED");
    }
    return out;
}

Json Gatekeeper::verify_media_shot(
    const std::filesystem::path& video_path,
    const std::string& flow_prompt,
    bool allow_silent)
{
    Json out = Json::object();
    if (!flow_prompt.empty()) {
        auto g = GuardHook::check_flow_prompt(flow_prompt);
        out["prompt_guard"] = g.to_json();
        if (!g.allowed) {
            out["ok"] = false;
            out["reason"] = g.rule_id;
            return out;
        }
    }
    out["file"] = wide_to_utf8(video_path.wstring());
    if (!std::filesystem::exists(video_path)) {
        out["ok"] = false; out["error"] = "VIDEO_NOT_FOUND"; return out;
    }

    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    MFStartup(MF_VERSION, MFSTARTUP_LITE);
    ComPtr<IMFSourceReader> reader;
    if (FAILED(MFCreateSourceReaderFromURL(video_path.c_str(), nullptr, &reader))) {
        out["ok"] = false; out["error"] = "MF_OPEN_FAILED"; return out;
    }
    PROPVARIANT var;
    PropVariantInit(&var);
    double duration_sec = 0.0;
    if (SUCCEEDED(reader->GetPresentationAttribute(MF_SOURCE_READER_MEDIASOURCE, MF_PD_DURATION, &var))) {
        duration_sec = static_cast<double>(var.uhVal.QuadPart) / 10000000.0;
        PropVariantClear(&var);
    }
    UINT32 vw = 0, vh = 0, fps_num = 0, fps_den = 1;
    ComPtr<IMFMediaType> mt;
    if (SUCCEEDED(reader->GetNativeMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, &mt))) {
        MFGetAttributeSize(mt.Get(), MF_MT_FRAME_SIZE, &vw, &vh);
        MFGetAttributeRatio(mt.Get(), MF_MT_FRAME_RATE, &fps_num, &fps_den);
    }
    double fps = fps_den ? (static_cast<double>(fps_num) / fps_den) : 0.0;
    bool fps_is_24 = (std::abs(fps - 24.0) <= 0.05);

    out["width"] = static_cast<int>(vw);
    out["height"] = static_cast<int>(vh);
    out["fps"] = fps;
    out["fps_is_24"] = fps_is_24;
    out["duration_sec"] = duration_sec;
    out["sha256"] = sha256_file_hex(video_path);

    // Run FFmpeg ebur128=peak=true loudness + true peak + subtitle stream audit
    std::wstring ff = resolve_ffmpeg_exe();
    std::wstring cmd = quote_arg_w(ff) + L" -hide_banner -nostats -i " +
                       quote_arg_w(video_path.wstring()) + L" -af ebur128=peak=true -f null -";
    auto pr = run_headless_process(cmd, L"", 30000, false);

    int subtitle_streams = 0;
    bool has_audio = (pr.stdout_str.find("Audio:") != std::string::npos);
    {
        size_t pos = 0;
        while ((pos = pr.stdout_str.find("Subtitle:", pos)) != std::string::npos) {
            ++subtitle_streams;
            pos += 9;
        }
    }

    double integrated_lufs = -99.0;
    double true_peak_dbtp = 99.0;
    bool loudness_parsed = false;
    if (has_audio) {
        size_t sum_pos = pr.stdout_str.rfind("Summary:");
        std::string tail = (sum_pos != std::string::npos) ? pr.stdout_str.substr(sum_pos) : pr.stdout_str;
        std::smatch m_i, m_p;
        static const std::regex re_i(R"(\bI:\s*(-?[0-9]+(?:\.[0-9]+)?)\s*LUFS)");
        static const std::regex re_p(R"(\bPeak:\s*(-?[0-9]+(?:\.[0-9]+)?)\s*dBFS)");
        if (std::regex_search(tail, m_i, re_i) && std::regex_search(tail, m_p, re_p)) {
            integrated_lufs = std::stod(m_i.str(1));
            true_peak_dbtp = std::stod(m_p.str(1));
            loudness_parsed = true;
        }
    }

    bool lufs_ok = allow_silent && !has_audio ? true : (loudness_parsed && std::abs(integrated_lufs - (-14.0)) <= 0.5);
    bool peak_ok = allow_silent && !has_audio ? true : (loudness_parsed && true_peak_dbtp <= -1.0);
    bool subs_ok = (subtitle_streams == 0);
    bool res_ok = (vw >= 640 && vh >= 360 && duration_sec > 0.5);

    out["has_audio"] = has_audio;
    out["subtitle_streams"] = subtitle_streams;
    out["integrated_lufs"] = integrated_lufs;
    out["true_peak_dbtp"] = true_peak_dbtp;
    out["lufs_ok"] = lufs_ok;
    out["true_peak_ok"] = peak_ok;
    out["zero_subtitle_streams"] = subs_ok;
    out["ok"] = (res_ok && fps_is_24 && subs_ok && lufs_ok && peak_ok);
    if (!out.get_bool("ok")) {
        if (!res_ok) out["reason"] = "RESOLUTION_OR_DURATION_INVALID";
        else if (!fps_is_24) out["reason"] = "FPS_NOT_24";
        else if (!subs_ok) out["reason"] = "EMBEDDED_SUBTITLE_STREAM_BLOCKED";
        else if (!has_audio && !allow_silent) out["reason"] = "AUDIO_STREAM_MISSING";
        else if (!peak_ok) out["reason"] = "TRUE_PEAK_EXCEEDED";
        else out["reason"] = "LUFS_OUT_OF_RANGE";
    }
    return out;
}

} // namespace shuji
