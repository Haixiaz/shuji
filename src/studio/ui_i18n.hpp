#pragma once
// Native Zero-Allocation-Friendly Bilingual UI Localization Engine (zh-CN <-> en-US) for ShuJi v1.0.1
#include <string>

namespace shuji::i18n {

// Translates ShuJi UI labels, headers, badges, settings, and dynamic formatted telemetry strings
// into idiomatic native English when English UI mode is active.
std::wstring translate_en(const std::wstring& src);

// Internal dictionary shards (kept modular <= 500 lines each)
const wchar_t* lookup_exact_core(const std::wstring& s);
const wchar_t* lookup_exact_settings(const std::wstring& s);
const wchar_t* lookup_exact_orbit(const std::wstring& s);
void translate_orbit_phrases(std::wstring& out);

} // namespace shuji::i18n
