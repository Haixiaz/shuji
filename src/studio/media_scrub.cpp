#include "media_scrub.hpp"
#include <mferror.h>
#include <propvarutil.h>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace shuji {

bool MediaScrubber::open_if_needed(const std::wstring& path) {
    if (path.empty()) return is_open();
    if (is_open() && current_path_ == path) return true;
    return open(path);
}

bool MediaScrubber::open(const std::wstring& path) {
    close();
    if (FAILED(MFStartup(MF_VERSION))) return false;
    mf_started_ = true;
    current_path_ = path;

    Microsoft::WRL::ComPtr<IMFAttributes> attrs;
    if (FAILED(MFCreateAttributes(&attrs, 2))) return false;
    attrs->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE);
    attrs->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, TRUE);

    if (FAILED(MFCreateSourceReaderFromURL(path.c_str(), attrs.Get(), &reader_))) {
        close();
        return false;
    }

    // Deselect audio, select first video stream
    reader_->SetStreamSelection(MF_SOURCE_READER_ALL_STREAMS, FALSE);
    reader_->SetStreamSelection(MF_SOURCE_READER_FIRST_VIDEO_STREAM, TRUE);

    // Query native duration & fps
    PROPVARIANT var;
    PropVariantInit(&var);
    if (SUCCEEDED(reader_->GetPresentationAttribute(MF_SOURCE_READER_MEDIASOURCE, MF_PD_DURATION, &var))) {
        if (var.vt == VT_UI8) duration_sec_ = static_cast<double>(var.uhVal.QuadPart) / 1e7;
    }
    PropVariantClear(&var);

    Microsoft::WRL::ComPtr<IMFMediaType> native_mt;
    if (SUCCEEDED(reader_->GetNativeMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, &native_mt))) {
        UINT32 num = 24, den = 1;
        if (SUCCEEDED(MFGetAttributeRatio(native_mt.Get(), MF_MT_FRAME_RATE, &num, &den)) && den > 0) {
            fps_ = static_cast<double>(num) / static_cast<double>(den);
        }
    }

    // Request uncompressed RGB32 (BGRA in memory)
    Microsoft::WRL::ComPtr<IMFMediaType> out_mt;
    if (FAILED(MFCreateMediaType(&out_mt))) { close(); return false; }
    out_mt->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
    out_mt->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32);
    if (FAILED(reader_->SetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, nullptr, out_mt.Get()))) {
        close();
        return false;
    }

    Microsoft::WRL::ComPtr<IMFMediaType> cur_mt;
    if (SUCCEEDED(reader_->GetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, &cur_mt))) {
        MFGetAttributeSize(cur_mt.Get(), MF_MT_FRAME_SIZE, &width_, &height_);
        UINT32 raw_stride = 0;
        if (SUCCEEDED(cur_mt->GetUINT32(MF_MT_DEFAULT_STRIDE, &raw_stride))) {
            stride_ = static_cast<int32_t>(raw_stride);
        } else {
            stride_ = static_cast<int32_t>(width_ * 4);
        }
    }

    if (width_ == 0 || height_ == 0) { close(); return false; }
    bgra_buf_.resize(static_cast<size_t>(width_) * height_ * 4, 0);
    last_frame_idx_ = -1;
    last_ts_hns_ = -1;
    bitmap_dirty_ = false;
    return true;
}

void MediaScrubber::close() {
    bitmap_.Reset();
    reader_.Reset();
    bgra_buf_.clear();
    current_path_.clear();
    width_ = height_ = 0;
    last_frame_idx_ = -1;
    last_ts_hns_ = -1;
    if (mf_started_) {
        MFShutdown();
        mf_started_ = false;
    }
}

void MediaScrubber::release_gpu_resources() {
    bitmap_.Reset();
    if (!bgra_buf_.empty() && last_frame_idx_ >= 0) bitmap_dirty_ = true;
}

bool MediaScrubber::decode_at(double sec) {
    if (!reader_ || width_ == 0 || height_ == 0) return false;
    sec = std::clamp(sec, 0.0, std::max(0.0, duration_sec_ - 0.04));
    LONGLONG target_hns = static_cast<LONGLONG>(sec * 1e7);

    // Fast sequential read path during smooth 24fps playback or +1f stepping (avoids keyframe re-seek stutter!)
    bool need_seek = (last_ts_hns_ < 0) || (target_hns < last_ts_hns_) || ((target_hns - last_ts_hns_) > 3500000LL);
    HRESULT hr = S_OK;
    if (need_seek) {
        PROPVARIANT pos;
        PropVariantInit(&pos);
        pos.vt = VT_I8;
        pos.hVal.QuadPart = target_hns;
        hr = reader_->SetCurrentPosition(GUID_NULL, pos);
        PropVariantClear(&pos);
        if (FAILED(hr)) return false;
    }

    // Advance from keyframe (or current sequential decode pos) to hit exact target_hns
    Microsoft::WRL::ComPtr<IMFSample> best_sample;
    LONGLONG best_ts = last_ts_hns_;
    int max_steps = need_seek ? 64 : 16;
    for (int step = 0; step < max_steps; ++step) {
        DWORD stream_idx = 0, flags = 0;
        LONGLONG ts = 0;
        Microsoft::WRL::ComPtr<IMFSample> sample;
        hr = reader_->ReadSample(MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, &stream_idx, &flags, &ts, &sample);
        if (FAILED(hr) || (flags & MF_SOURCE_READERF_ENDOFSTREAM)) break;
        if (!sample) continue;
        best_sample = sample;
        best_ts = ts;
        if (ts + 200000 >= target_hns) break; // within 20ms
    }

    if (!best_sample) return false;
    last_ts_hns_ = best_ts;

    Microsoft::WRL::ComPtr<IMFMediaBuffer> buf;
    if (FAILED(best_sample->ConvertToContiguousBuffer(&buf))) return false;

    BYTE* data = nullptr;
    DWORD max_len = 0, cur_len = 0;
    if (FAILED(buf->Lock(&data, &max_len, &cur_len))) return false;

    const size_t dst_row = static_cast<size_t>(width_) * 4;
    const int32_t src_pitch = (stride_ == 0) ? static_cast<int32_t>(dst_row) : stride_;
    const bool bottom_up = (src_pitch < 0);
    const size_t abs_pitch = static_cast<size_t>(std::abs(src_pitch));

    if (cur_len >= abs_pitch * height_) {
        for (uint32_t y = 0; y < height_; ++y) {
            const uint32_t sy = bottom_up ? (height_ - 1 - y) : y;
            const BYTE* src = data + static_cast<size_t>(sy) * abs_pitch;
            uint8_t* dst = bgra_buf_.data() + static_cast<size_t>(y) * dst_row;
            std::memcpy(dst, src, dst_row);
            // Force opaque alpha (RGB32 has undefined X byte)
            for (uint32_t x = 0; x < width_; ++x) dst[x * 4 + 3] = 255;
        }
        bitmap_dirty_ = true;
    }

    buf->Unlock();
    return bitmap_dirty_;
}

ID2D1Bitmap1* MediaScrubber::get_frame_bitmap(double target_sec, ID2D1DeviceContext* ctx) {
    if (!reader_ || !ctx || width_ == 0 || height_ == 0) return nullptr;
    const double quant_fps = std::clamp(fps_, 12.0, 30.0);
    const int frame_idx = static_cast<int>(std::floor(std::max(0.0, target_sec) * quant_fps + 0.5));
    if (frame_idx != last_frame_idx_) {
        if (decode_at(target_sec)) {
            last_frame_idx_ = frame_idx;
        }
    }

    if (bitmap_dirty_ || !bitmap_) {
        if (!bitmap_) {
            D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
                D2D1_BITMAP_OPTIONS_NONE,
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
            if (FAILED(ctx->CreateBitmap(D2D1::SizeU(width_, height_), bgra_buf_.data(), width_ * 4, &props, &bitmap_))) {
                return nullptr;
            }
        } else {
            D2D1_RECT_U r = D2D1::RectU(0, 0, width_, height_);
            bitmap_->CopyFromMemory(&r, bgra_buf_.data(), width_ * 4);
        }
        bitmap_dirty_ = false;
    }
    return bitmap_.Get();
}

} // namespace shuji
