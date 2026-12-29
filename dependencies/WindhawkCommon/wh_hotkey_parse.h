#pragma once

#include <windows.h>

#include <cwchar>
#include <cwctype>
#include <string>

namespace wh_common {

inline std::wstring TrimUpperHotkeyToken(const std::wstring& input) {
    size_t start = 0;
    while (start < input.size() && iswspace(input[start])) {
        ++start;
    }
    size_t end = input.size();
    while (end > start && iswspace(input[end - 1])) {
        --end;
    }
    std::wstring out;
    out.reserve(end - start);
    for (size_t i = start; i < end; ++i) {
        out.push_back(static_cast<wchar_t>(towupper(input[i])));
    }
    return out;
}

inline bool ParseHotkeyKeyToken(const std::wstring& token, UINT& outVk) {
    if (token.size() == 1 && ((token[0] >= L'A' && token[0] <= L'Z') ||
                              (token[0] >= L'0' && token[0] <= L'9'))) {
        outVk = static_cast<UINT>(token[0]);
        return true;
    }
    if (token.size() >= 2 && token[0] == L'F' &&
        token[1] >= L'0' && token[1] <= L'9') {
        wchar_t* endPtr = nullptr;
        unsigned long fNum = wcstoul(token.c_str() + 1, &endPtr, 10);
        if (endPtr && *endPtr == L'\0' && fNum >= 1 && fNum <= 24) {
            outVk = static_cast<UINT>(VK_F1 + (fNum - 1));
            return true;
        }
    }
    if (token.size() == 7 && token.rfind(L"NUMPAD", 0) == 0 &&
        token[6] >= L'0' && token[6] <= L'9') {
        outVk = static_cast<UINT>(VK_NUMPAD0 + (token[6] - L'0'));
        return true;
    }

    struct KeyAlias {
        const wchar_t* name;
        UINT vk;
    };
    static constexpr KeyAlias kAliases[] = {
        // Numpad & punctuation
        {L"*", VK_MULTIPLY},
        {L"MULTIPLY", VK_MULTIPLY},
        {L"NUM*", VK_MULTIPLY},
        {L"NUMPAD*", VK_MULTIPLY},
        {L"NUMPADMULTIPLY", VK_MULTIPLY},
        {L"/", VK_DIVIDE},
        {L"DIVIDE", VK_DIVIDE},
        {L"NUM/", VK_DIVIDE},
        {L"NUMPAD/", VK_DIVIDE},
        {L"NUMPADDIVIDE", VK_DIVIDE},
        {L"OEM/", VK_OEM_2},
        {L"SLASH", VK_OEM_2},
        {L"+", VK_OEM_PLUS},
        {L"=", VK_OEM_PLUS},
        {L"OEM+", VK_OEM_PLUS},
        {L"OEMPLUS", VK_OEM_PLUS},
        {L"PLUS", VK_OEM_PLUS},
        {L"EQUALS", VK_OEM_PLUS},
        {L"-", VK_OEM_MINUS},
        {L"OEM-", VK_OEM_MINUS},
        {L"OEMMINUS", VK_OEM_MINUS},
        {L"MINUS", VK_OEM_MINUS},
        {L"ADD", VK_ADD},
        {L"NUM+", VK_ADD},
        {L"NUMPAD+", VK_ADD},
        {L"NUMPADADD", VK_ADD},
        {L"SUBTRACT", VK_SUBTRACT},
        {L"NUM-", VK_SUBTRACT},
        {L"NUMPAD-", VK_SUBTRACT},
        {L"NUMPADSUBTRACT", VK_SUBTRACT},
        {L"DECIMAL", VK_DECIMAL},
        {L"NUM.", VK_DECIMAL},
        {L"\\", VK_OEM_5},
        {L"BACKSLASH", VK_OEM_5},
        {L"[", VK_OEM_4},
        {L"]", VK_OEM_6},
        {L";", VK_OEM_1},
        {L"'", VK_OEM_7},
        {L",", VK_OEM_COMMA},
        {L".", VK_OEM_PERIOD},
        {L"`", VK_OEM_3},
        {L"TILDE", VK_OEM_3},
        // Volume & Media keys
        {L"VOLUMEMUTE", VK_VOLUME_MUTE},
        {L"VOLMUTE", VK_VOLUME_MUTE},
        {L"MUTE", VK_VOLUME_MUTE},
        {L"VOLUMEDOWN", VK_VOLUME_DOWN},
        {L"VOLDOWN", VK_VOLUME_DOWN},
        {L"VOLUMEUP", VK_VOLUME_UP},
        {L"VOLUP", VK_VOLUME_UP},
        {L"MEDIAPLAYPAUSE", VK_MEDIA_PLAY_PAUSE},
        {L"PLAYPAUSE", VK_MEDIA_PLAY_PAUSE},
        {L"PLAY", VK_MEDIA_PLAY_PAUSE},
        {L"MEDIAPREVTRACK", VK_MEDIA_PREV_TRACK},
        {L"MEDIAPREVIOUSTRACK", VK_MEDIA_PREV_TRACK},
        {L"PREVTRACK", VK_MEDIA_PREV_TRACK},
        {L"PREVIOUSTRACK", VK_MEDIA_PREV_TRACK},
        {L"MEDIANEXTTRACK", VK_MEDIA_NEXT_TRACK},
        {L"NEXTTRACK", VK_MEDIA_NEXT_TRACK},
        {L"MEDIASTOP", VK_MEDIA_STOP},
        {L"STOP", VK_MEDIA_STOP},
        // Browser & Launch keys
        {L"BROWSERBACK", VK_BROWSER_BACK},
        {L"BROWSERFORWARD", VK_BROWSER_FORWARD},
        {L"BROWSERREFRESH", VK_BROWSER_REFRESH},
        {L"BROWSERHOME", VK_BROWSER_HOME},
        {L"LAUNCHMAIL", VK_LAUNCH_MAIL},
        {L"LAUNCHMEDIA", VK_LAUNCH_MEDIA_SELECT},
        {L"LAUNCHAPP1", VK_LAUNCH_APP1},
        {L"LAUNCHAPP2", VK_LAUNCH_APP2},
        // Navigation, editing & system keys
        {L"PAUSE", VK_PAUSE},
        {L"SCROLL", VK_SCROLL},
        {L"SCROLLLOCK", VK_SCROLL},
        {L"PRINTSCREEN", VK_SNAPSHOT},
        {L"PRTSC", VK_SNAPSHOT},
        {L"INSERT", VK_INSERT},
        {L"INS", VK_INSERT},
        {L"DELETE", VK_DELETE},
        {L"DEL", VK_DELETE},
        {L"HOME", VK_HOME},
        {L"END", VK_END},
        {L"PAGEUP", VK_PRIOR},
        {L"PGUP", VK_PRIOR},
        {L"PAGEDOWN", VK_NEXT},
        {L"PGDN", VK_NEXT},
        {L"SPACE", VK_SPACE},
        {L"ESC", VK_ESCAPE},
        {L"ESCAPE", VK_ESCAPE},
        {L"TAB", VK_TAB},
        {L"ENTER", VK_RETURN},
        {L"RETURN", VK_RETURN},
        {L"BACKSPACE", VK_BACK},
        {L"BACK", VK_BACK},
        {L"UP", VK_UP},
        {L"DOWN", VK_DOWN},
        {L"LEFT", VK_LEFT},
        {L"RIGHT", VK_RIGHT},
        {L"CAPSLOCK", VK_CAPITAL},
        {L"APPS", VK_APPS},
        {L"MENU", VK_APPS},
        {L"SLEEP", VK_SLEEP},
    };

    for (const auto& alias : kAliases) {
        if (token == alias.name) {
            outVk = alias.vk;
            return true;
        }
    }

    const wchar_t* hexStart = nullptr;
    if (token.size() >= 3 && token[0] == L'0' && token[1] == L'X') {
        hexStart = token.c_str() + 2;
    } else if (token.size() >= 6 && token[0] == L'V' && token[1] == L'K' &&
               token[2] == L'_' && token[3] == L'0' && token[4] == L'X') {
        hexStart = token.c_str() + 5;
    }
    if (hexStart &&
        ((hexStart[0] >= L'0' && hexStart[0] <= L'9') ||
         (hexStart[0] >= L'A' && hexStart[0] <= L'F') ||
         (hexStart[0] >= L'a' && hexStart[0] <= L'f'))) {
        wchar_t* endPtr = nullptr;
        unsigned long vkVal = wcstoul(hexStart, &endPtr, 16);
        if (endPtr && *endPtr == L'\0' && vkVal >= 1 && vkVal <= 0xFE) {
            outVk = static_cast<UINT>(vkVal);
            return true;
        }
    }

    return false;
}

inline std::wstring FormatHotkeySpec(UINT mods, const std::wstring& key) {
    std::wstring out;
    if (mods & MOD_CONTROL) {
        out += L"Ctrl+";
    }
    if (mods & MOD_ALT) {
        out += L"Alt+";
    }
    if (mods & MOD_SHIFT) {
        out += L"Shift+";
    }
    if (mods & MOD_WIN) {
        out += L"Win+";
    }
    out += key;
    return out;
}

struct HotkeySpec {
    UINT mods = 0;
    UINT vk = 0;
    std::wstring keyName;
    std::wstring displaySpec;
    bool valid = false;
};

inline HotkeySpec BuildHotkeySpec(bool win,
                                  bool ctrl,
                                  bool alt,
                                  bool shift,
                                  const std::wstring& rawKey) {
    HotkeySpec spec{};
    const std::wstring key = TrimUpperHotkeyToken(rawKey);
    if (key.empty()) {
        return spec;
    }
    UINT vk = 0;
    if (!ParseHotkeyKeyToken(key, vk)) {
        return spec;
    }
    UINT mods = 0;
    if (win) mods |= MOD_WIN;
    if (ctrl) mods |= MOD_CONTROL;
    if (alt) mods |= MOD_ALT;
    if (shift) mods |= MOD_SHIFT;
    spec.mods = mods;
    spec.vk = vk;
    spec.keyName = key;
    spec.displaySpec = FormatHotkeySpec(mods, key);
    spec.valid = true;
    return spec;
}

}  // namespace wh_common
