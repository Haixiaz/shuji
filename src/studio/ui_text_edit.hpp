#pragma once
// Shared DirectWrite Text-Editing State Machine for shuji-studio.exe v1.1.0 
// Supports Caret Left/Right/Home/End, Backspace/Delete, Selection, Ctrl+A/C/X/V & Shift+Enter newline.
#include <windows.h>
#include <algorithm>
#include <cstring>
#include <string>

namespace shuji::textedit {

struct CursorState {
    size_t caret = 0;
    size_t anchor = 0;
    bool initialized = false;

    void clamp(const std::wstring& s) {
        if (!initialized) {
            caret = s.size();
            anchor = s.size();
            initialized = true;
            return;
        }
        if (caret > s.size()) caret = s.size();
        if (anchor > s.size()) anchor = s.size();
    }

    void move_to_end(const std::wstring& s) {
        caret = s.size();
        anchor = s.size();
        initialized = true;
    }

    bool has_selection() const { return caret != anchor; }
    size_t sel_start() const { return std::min(caret, anchor); }
    size_t sel_end() const { return std::max(caret, anchor); }
};

inline bool copy_wstring_clipboard(const std::wstring& s) {
    if (!OpenClipboard(nullptr)) return false;
    EmptyClipboard();
    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, (s.size() + 1) * sizeof(wchar_t));
    if (hg) {
        if (void* ptr = GlobalLock(hg)) {
            std::memcpy(ptr, s.c_str(), (s.size() + 1) * sizeof(wchar_t));
            GlobalUnlock(hg);
        }
        SetClipboardData(CF_UNICODETEXT, hg);
    }
    CloseClipboard();
    return hg != nullptr;
}

inline std::wstring paste_wstring_clipboard(bool allow_newline) {
    std::wstring out;
    if (!OpenClipboard(nullptr)) return out;
    if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) {
        if (const wchar_t* s = static_cast<const wchar_t*>(GlobalLock(h))) {
            out.assign(s);
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    // Normalize CRLF -> LF (or space if single-line)
    std::wstring clean;
    clean.reserve(out.size());
    for (size_t i = 0; i < out.size(); ++i) {
        wchar_t c = out[i];
        if (c == L'\r') continue;
        if (c == L'\n') clean.push_back(allow_newline ? L'\n' : L' ');
        else if (c >= 32 || c == L'\t') clean.push_back(c);
    }
    return clean;
}

inline bool delete_selection(std::wstring& s, CursorState& cur) {
    cur.clamp(s);
    if (!cur.has_selection()) return false;
    size_t a = cur.sel_start(), b = cur.sel_end();
    s.erase(a, b - a);
    cur.caret = a;
    cur.anchor = a;
    return true;
}

inline void insert_text(std::wstring& s, CursorState& cur, const std::wstring& ins, size_t max_len = 4096) {
    cur.clamp(s);
    delete_selection(s, cur);
    if (ins.empty()) return;
    size_t avail = (s.size() < max_len) ? (max_len - s.size()) : 0;
    if (avail == 0) return;
    std::wstring cut = (ins.size() > avail) ? ins.substr(0, avail) : ins;
    s.insert(cur.caret, cut);
    cur.caret += cut.size();
    cur.anchor = cur.caret;
}

inline void insert_char(std::wstring& s, CursorState& cur, wchar_t ch, size_t max_len = 4096) {
    std::wstring one(1, ch);
    insert_text(s, cur, one, max_len);
}

// Returns true if key was consumed by text editing
inline bool handle_edit_key(std::wstring& s, CursorState& cur, WPARAM vk, bool shift, bool ctrl,
                            bool allow_newline, size_t max_len = 4096) {
    cur.clamp(s);
    if (ctrl) {
        if (vk == 'A') {
            cur.anchor = 0;
            cur.caret = s.size();
            return true;
        }
        if (vk == 'C') {
            std::wstring slice = cur.has_selection()
                ? s.substr(cur.sel_start(), cur.sel_end() - cur.sel_start())
                : s;
            if (!slice.empty()) copy_wstring_clipboard(slice);
            return true;
        }
        if (vk == 'X') {
            std::wstring slice = cur.has_selection()
                ? s.substr(cur.sel_start(), cur.sel_end() - cur.sel_start())
                : s;
            if (!slice.empty()) copy_wstring_clipboard(slice);
            if (cur.has_selection()) delete_selection(s, cur);
            else { s.clear(); cur.caret = 0; cur.anchor = 0; }
            return true;
        }
        if (vk == 'V') {
            std::wstring paste = paste_wstring_clipboard(allow_newline);
            if (!paste.empty()) insert_text(s, cur, paste, max_len);
            return true;
        }
        return false;
    }

    if (vk == VK_LEFT) {
        if (!shift && cur.has_selection()) {
            cur.caret = cur.sel_start();
            cur.anchor = cur.caret;
        } else if (cur.caret > 0) {
            --cur.caret;
            if (!shift) cur.anchor = cur.caret;
        }
        return true;
    }
    if (vk == VK_RIGHT) {
        if (!shift && cur.has_selection()) {
            cur.caret = cur.sel_end();
            cur.anchor = cur.caret;
        } else if (cur.caret < s.size()) {
            ++cur.caret;
            if (!shift) cur.anchor = cur.caret;
        }
        return true;
    }
    if (vk == VK_HOME) {
        cur.caret = 0;
        if (!shift) cur.anchor = 0;
        return true;
    }
    if (vk == VK_END) {
        cur.caret = s.size();
        if (!shift) cur.anchor = cur.caret;
        return true;
    }
    if (vk == VK_BACK) {
        if (!delete_selection(s, cur) && cur.caret > 0) {
            s.erase(cur.caret - 1, 1);
            --cur.caret;
            cur.anchor = cur.caret;
        }
        return true;
    }
    if (vk == VK_DELETE) {
        if (!delete_selection(s, cur) && cur.caret < s.size()) {
            s.erase(cur.caret, 1);
            cur.anchor = cur.caret;
        }
        return true;
    }
    if (vk == VK_RETURN && shift && allow_newline) {
        insert_char(s, cur, L'\n', max_len);
        return true;
    }
    return false;
}

} // namespace shuji::textedit
