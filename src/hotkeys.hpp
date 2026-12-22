#pragma once
#include <windows.h>
#include <sstream>
#include <string>
#include <vector>
#include "storage.hpp"

namespace Vortex {

struct HotkeyBinding {
    std::wstring id;
    std::wstring label;
    bool ctrl = false;
    bool shift = false;
    bool alt = false;
    UINT vk = 0; // 0 = unbound
};

inline std::vector<HotkeyBinding> DefaultHotkeys() {
    return {
        {L"new_tab",        L"Новая вкладка",          true,  false, false, 'T'},
        {L"close_tab",      L"Закрыть вкладку",        true,  false, false, 'W'},
        {L"next_tab",       L"Следующая вкладка",      true,  false, false, VK_TAB},
        {L"restore_tab",    L"Восстановить вкладку",   true,  true,  false, 'T'},
        {L"focus_omni",     L"Адресная строка",        true,  false, false, 'L'},
        {L"reload",         L"Обновить страницу",      false, false, false, VK_F5},
        {L"bookmark",       L"В закладки",             true,  false, false, 'D'},
        {L"bookmarks_page", L"Открыть закладки",       true,  false, false, 'B'},
        {L"history_page",   L"Открыть историю",        true,  false, false, 'H'},
        {L"notes",          L"Быстрые заметки",        true,  false, false, 'N'},
        {L"split",          L"Сплит-экран",            true,  true,  false, 'S'},
        {L"topmost",        L"Поверх всех окон",       false, false, false, VK_F9},
        {L"fullscreen",     L"На весь экран",          false, false, false, VK_F11},
    };
}

inline std::wstring VkToName(UINT vk) {
    if (vk == 0) return L"";
    if (vk >= 'A' && vk <= 'Z') return std::wstring(1, static_cast<wchar_t>(vk));
    if (vk >= '0' && vk <= '9') return std::wstring(1, static_cast<wchar_t>(vk));
    if (vk >= VK_F1 && vk <= VK_F12) return L"F" + std::to_wstring(vk - VK_F1 + 1);
    switch (vk) {
        case VK_TAB: return L"Tab";
        case VK_SPACE: return L"Space";
        case VK_RETURN: return L"Enter";
        case VK_BACK: return L"Backspace";
        case VK_DELETE: return L"Delete";
        case VK_INSERT: return L"Insert";
        case VK_HOME: return L"Home";
        case VK_END: return L"End";
        case VK_PRIOR: return L"PgUp";
        case VK_NEXT: return L"PgDn";
        case VK_LEFT: return L"Left";
        case VK_RIGHT: return L"Right";
        case VK_UP: return L"Up";
        case VK_DOWN: return L"Down";
        case VK_OEM_3: return L"~";
        case VK_OEM_MINUS: return L"-";
        case VK_OEM_PLUS: return L"=";
        case VK_OEM_4: return L"[";
        case VK_OEM_6: return L"]";
        default: {
            wchar_t buf[32] = {};
            UINT scan = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
            if (GetKeyNameTextW(static_cast<LONG>(scan << 16), buf, 32) > 0) return buf;
            return L"VK" + std::to_wstring(vk);
        }
    }
}

inline std::wstring FormatHotkey(const HotkeyBinding& hb) {
    if (hb.vk == 0) return L"Не назначено";
    std::wstring s;
    if (hb.ctrl) s += L"Ctrl+";
    if (hb.shift) s += L"Shift+";
    if (hb.alt) s += L"Alt+";
    s += VkToName(hb.vk);
    return s;
}

inline bool MatchesHotkey(const HotkeyBinding& hb, bool ctrl, bool shift, bool alt, WPARAM vk) {
    return hb.vk != 0 && hb.vk == static_cast<UINT>(vk) &&
           hb.ctrl == ctrl && hb.shift == shift && hb.alt == alt;
}

inline std::vector<HotkeyBinding> LoadHotkeys(const std::wstring& dataDir) {
    auto defs = DefaultHotkeys();
    std::wstring text = ReadUtf8File(dataDir + L"\\hotkeys.tsv");
    if (text.empty()) return defs;

    for (const auto& line : SplitLinesW(text)) {
        std::vector<std::wstring> cols;
        size_t pos = 0;
        while (pos <= line.size()) {
            size_t t = line.find(L'\t', pos);
            if (t == std::wstring::npos) { cols.push_back(line.substr(pos)); break; }
            cols.push_back(line.substr(pos, t - pos));
            pos = t + 1;
        }
        if (cols.size() < 5) continue;
        for (auto& hb : defs) {
            if (hb.id == cols[0]) {
                hb.ctrl = (cols[1] == L"1");
                hb.shift = (cols[2] == L"1");
                hb.alt = (cols[3] == L"1");
                hb.vk = static_cast<UINT>(_wtoi(cols[4].c_str()));
                break;
            }
        }
    }
    return defs;
}

inline bool SaveHotkeys(const std::wstring& dataDir, const std::vector<HotkeyBinding>& list) {
    std::wostringstream oss;
    for (const auto& hb : list) {
        oss << hb.id << L'\t'
            << (hb.ctrl ? L"1" : L"0") << L'\t'
            << (hb.shift ? L"1" : L"0") << L'\t'
            << (hb.alt ? L"1" : L"0") << L'\t'
            << hb.vk << L"\r\n";
    }
    return WriteUtf8File(dataDir + L"\\hotkeys.tsv", oss.str());
}

} // namespace Vortex
