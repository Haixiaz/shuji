#pragma once
// Pure Windows Native Media Foundation 24fps Frame-Accurate Video Scrubber
// Zero ffmpeg, zero Web/HTML <video>, direct GPU ID2D1Bitmap1 upload.
#include <windows.h>
#include <wrl/client.h>
#include <d2d1_3.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <string>
#include <vector>

namespace shuji {

class MediaScrubber {
public:
    MediaScrubber() = default;
    ~MediaScrubber() { close(); }

    MediaScrubber(const MediaScrubber&) = delete;
    MediaScrubber& operator=(const MediaScrubber&) = delete;

    bool open(const std::wstring& path);
    bool open_if_needed(const std::wstring& path);
    void close();

    // Decodes frame near target_sec (quantized to 24fps) and uploads to D2D bitmap.
    ID2D1Bitmap1* get_frame_bitmap(double target_sec, ID2D1DeviceContext* ctx);
    void release_gpu_resources();

    bool is_open() const { return reader_ != nullptr; }
    const std::wstring& current_path() const { return current_path_; }
    double duration() const { return duration_sec_; }
    uint32_t width() const { return width_; }
    uint32_t height() const { return height_; }
    double fps() const { return fps_; }

private:
    bool decode_at(double sec);

    bool mf_started_ = false;
    std::wstring current_path_;
    Microsoft::WRL::ComPtr<IMFSourceReader> reader_;
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> bitmap_;
    uint32_t width_ = 0;
    uint32_t height_ = 0;
    int32_t stride_ = 0;
    double duration_sec_ = 8.04;
    double fps_ = 24.0;
    int last_frame_idx_ = -1;
    LONGLONG last_ts_hns_ = -1;
    std::vector<uint8_t> bgra_buf_;
    bool bitmap_dirty_ = false;
};

} // namespace shuji
