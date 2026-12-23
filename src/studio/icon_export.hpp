#pragma once
#include <string>

namespace shuji {

// Renders the 「枢机」 brand emblem via Direct2D and writes a multi-size PNG-compressed .ico (16..256).
// Optionally writes a 1024px PNG preview. Requires COM initialized on the calling thread.
bool export_brand_icon(const std::wstring& ico_path, const std::wstring& preview_png_path = L"");

} // namespace shuji
