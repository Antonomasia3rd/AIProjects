#pragma once
// Opt-in adaptive text policy. No platform APIs or content/provider dependency.
#include <algorithm>
#include <cwctype>
#include <string>
#include <vector>
namespace aip { namespace content {
inline constexpr const wchar_t* TextPresentationStyles[] = {L"caption",L"captionSubtle",L"body",L"bodySubtle",L"base",L"baseSubtle",
    L"subtitle",L"subtitleSubtle",L"title",L"titleSubtle",L"titleNumeral",L"subheader",L"subheaderSubtle",L"subheaderNumeral",L"header",L"headerSubtle",L"headerNumeral"};
inline constexpr const wchar_t* TextPresentationKeys[] = {L"TextPreset",L"TextStyle",L"TextSecondaryStyle",L"TextBadgeStyle",L"TextWrap",
    L"TextMaxLines",L"TextSecondaryMaxLines",L"TextBadgeMaxLines",L"TextAlign",L"TextStacking",L"TextGapLines",L"TextIconPlacement",L"TextIconScalePercent",L"TextRowSpacing"};
struct TextPresentation {
    std::wstring preset = L"Default", primaryStyle = L"caption", secondaryStyle = L"captionSubtle", badgeStyle = L"captionSubtle";
    bool wrap = true;
    int primaryLines = 2, secondaryLines = 2, badgeLines = 2, gapLines = 0;
    std::wstring align = L"left", stacking = L"top";
    std::wstring iconPlacement=L"Right";int iconScalePercent=100,rowSpacing=6;
    bool Active() const { return preset != L"Default"; }
};
inline std::wstring TextPresentationLower(std::wstring value) {
    const auto first = value.find_first_not_of(L" \r\n\t");
    if (first == std::wstring::npos) return {};
    value = value.substr(first, value.find_last_not_of(L" \r\n\t") - first + 1);
    for (auto& ch : value) ch = static_cast<wchar_t>(std::towlower(ch)); return value;
}
inline bool IsTextPresentationKey(const std::wstring& key) {
    for (const auto* known : TextPresentationKeys) if (TextPresentationLower(key) == TextPresentationLower(known)) return true;
    return false;
}
inline bool IsGameTextLayoutKey(const std::wstring& key){const auto k=TextPresentationLower(key);return k==L"texticonplacement"||k==L"texticonscalepercent"||k==L"textrowspacing";}
inline bool NormalizeTextPresentationSetting(const std::wstring& key, std::wstring& value, std::wstring& error, bool inherit = false) {
    const auto k = TextPresentationLower(key), v = TextPresentationLower(value);
    error = key + L": invalid text presentation value.";
    if (k == L"textpreset") {
        for (const auto* choice : {L"Default",L"Custom",L"RssHeadlines",L"Inherit"}) if (v == TextPresentationLower(choice) && (inherit || std::wstring(choice) != L"Inherit")) { value = choice; error.clear(); return true; }
    } else if (k == L"textstyle" || k == L"textsecondarystyle" || k == L"textbadgestyle") {
        for (const auto* style : TextPresentationStyles) if (v == TextPresentationLower(style)) { value = style; error.clear(); return true; }
    } else if (k == L"textwrap") {
        if (v == L"true" || v == L"yes" || v == L"on" || v == L"1") value = L"1";
        else if (v == L"false" || v == L"no" || v == L"off" || v == L"0") value = L"0"; else return false;
        error.clear(); return true;
    } else if(k==L"texticonplacement"){
        for(const auto* choice:{L"Right",L"Left",L"None"})if(v==TextPresentationLower(choice)){value=choice;error.clear();return true;}
    } else if(k==L"texticonscalepercent"||k==L"textrowspacing"){
        if(v.empty()||v.size()>3||!std::all_of(v.begin(),v.end(),[](wchar_t c){return c>=L'0'&&c<=L'9';}))return false;
        int number=0;for(const auto c:v)number=number*10+c-L'0';const int minimum=k==L"textrowspacing"?0:25,maximum=k==L"textrowspacing"?24:200;
        if(number<minimum||number>maximum)return false;value=std::to_wstring(number);error.clear();return true;
    } else if (k == L"textalign" || k == L"textstacking") {
        const std::vector<std::wstring> choices = k == L"textalign" ? std::vector<std::wstring>{L"left",L"center",L"right"} : std::vector<std::wstring>{L"top",L"center",L"bottom"};
        if (std::find(choices.begin(), choices.end(), v) != choices.end()) { value = v; error.clear(); return true; }
    } else if (k == L"textmaxlines" || k == L"textsecondarymaxlines" || k == L"textbadgemaxlines" || k == L"textgaplines") {
        const bool gap = k == L"textgaplines";
        if (v.size() == 1 && v[0] >= (gap ? L'0' : L'1') && v[0] <= (gap ? L'2' : L'8')) { value = v; error.clear(); return true; }
    }
    return false;
}
template<class Reader> bool ReadTextPresentation(Reader read, const std::wstring& section, TextPresentation& output, std::wstring& error, const TextPresentation* inherited = nullptr) {
    TextPresentation value = inherited ? *inherited : TextPresentation{};
    auto preset = read(section.c_str(), L"TextPreset", inherited ? L"Inherit" : L"Default");
    if (!NormalizeTextPresentationSetting(L"TextPreset", preset, error, inherited != nullptr)) return false;
    if (preset != L"Inherit") value.preset = preset;
    if (preset == L"RssHeadlines") { value.primaryStyle = L"base"; value.primaryLines = 3; value.secondaryLines = 2; value.badgeLines = 1; value.wrap = true; value.gapLines = 0; }
    const auto get = [&](const wchar_t* key, const std::wstring& fallback, std::wstring& target) {
        auto candidate = read(section.c_str(), key, fallback.c_str());
        if (!NormalizeTextPresentationSetting(key, candidate, error, inherited != nullptr)) return false;
        target = std::move(candidate); return true;
    };
    if (!get(L"TextStyle", value.primaryStyle, value.primaryStyle) || !get(L"TextSecondaryStyle", value.secondaryStyle, value.secondaryStyle) ||
        !get(L"TextBadgeStyle", value.badgeStyle, value.badgeStyle) || !get(L"TextAlign", value.align, value.align) || !get(L"TextStacking", value.stacking, value.stacking)) return false;
    std::wstring parsed;
    if (!get(L"TextWrap", value.wrap ? L"1" : L"0", parsed)) return false; value.wrap = parsed == L"1";
    if (!get(L"TextMaxLines", std::to_wstring(value.primaryLines), parsed)) return false; value.primaryLines = parsed[0] - L'0';
    if (!get(L"TextSecondaryMaxLines", std::to_wstring(value.secondaryLines), parsed)) return false; value.secondaryLines = parsed[0] - L'0';
    if (!get(L"TextBadgeMaxLines", std::to_wstring(value.badgeLines), parsed)) return false; value.badgeLines = parsed[0] - L'0';
    if (!get(L"TextGapLines", std::to_wstring(value.gapLines), parsed)) return false; value.gapLines = parsed[0] - L'0';
    if(!get(L"TextIconPlacement",value.iconPlacement,value.iconPlacement))return false;
    if(!get(L"TextIconScalePercent",std::to_wstring(value.iconScalePercent),parsed))return false;value.iconScalePercent=std::stoi(parsed);
    if(!get(L"TextRowSpacing",std::to_wstring(value.rowSpacing),parsed))return false;value.rowSpacing=std::stoi(parsed);
    output = std::move(value); error.clear(); return true;
}
inline std::wstring TextPresentationKey(const TextPresentation& p) {
    return p.preset+L":"+p.primaryStyle+L":"+p.secondaryStyle+L":"+p.badgeStyle+L":"+std::to_wstring(p.wrap)+L":"+
        std::to_wstring(p.primaryLines)+L":"+std::to_wstring(p.secondaryLines)+L":"+std::to_wstring(p.badgeLines)+L":"+p.align+L":"+p.stacking+L":"+std::to_wstring(p.gapLines)+
        L":"+p.iconPlacement+L":"+std::to_wstring(p.iconScalePercent)+L":"+std::to_wstring(p.rowSpacing);
}
inline int TextStylePixels(const std::wstring& style) {
    if (style.compare(0,9,L"subheader") == 0) return 34;
    if (style.compare(0,6,L"header") == 0) return 46;
    if (style.compare(0,8,L"subtitle") == 0) return 20;
    if (style.compare(0,5,L"title") == 0) return 24;
    return style.compare(0,7,L"caption") == 0 ? 12 : 15;
}
inline void TextPresentationAttribute(std::wstring& tag, const std::wstring& key, const std::wstring& value) {
    const auto marker = L" " + key + L"=\""; const auto at = tag.find(marker);
    if (at == std::wstring::npos) {
        const auto insertAt = tag.size() >= 2 && tag[tag.size() - 2] == L'/' && tag.back() == L'>' ? tag.size() - 2 : tag.size() - 1;
        tag.insert(insertAt, marker + value + L"\"");
    } else { const auto start = at + marker.size(), end = tag.find(L'\"',start); if (end != std::wstring::npos) tag.replace(start,end-start,value); }
}
inline bool TextPresentationTagIs(const std::wstring& tag, const wchar_t* name, std::size_t length) {
    if (tag.size() <= length || tag.compare(0, length, name) != 0) return false;
    const auto next = tag[length];
    return next == L' ' || next == L'\t' || next == L'\r' || next == L'\n' || next == L'>' || next == L'/';
}
inline std::wstring ApplyTextPresentationXml(const std::wstring& xml, const TextPresentation& p) {
    if (!p.Active()) return xml;
    std::wstring out; std::size_t pos = 0; unsigned role = 0;
    while (pos < xml.size()) {
        const auto begin = xml.find(L'<',pos); if (begin == std::wstring::npos) { out += xml.substr(pos); break; }
        out += xml.substr(pos,begin-pos);
        wchar_t quote = 0; std::size_t end = begin + 1;
        for (; end < xml.size(); ++end) {
            const auto c = xml[end];
            if (quote) { if (c == quote) quote = 0; }
            else if (c == L'"' || c == L'\'') quote = c;
            else if (c == L'>') break;
        }
        if (end >= xml.size()) { out += xml.substr(begin); break; }
        auto tag = xml.substr(begin,end-begin+1);
        if (TextPresentationTagIs(tag,L"<binding",8) || TextPresentationTagIs(tag,L"<subgroup",9)) { TextPresentationAttribute(tag,L"hint-textStacking",p.stacking); role = 0; }
        if (TextPresentationTagIs(tag,L"<group",6)) role = 0;
        if (TextPresentationTagIs(tag,L"<text",5)) {
            if (role && p.gapLines) out += L"<text hint-style=\"caption\" hint-minLines=\""+std::to_wstring(p.gapLines)+L"\" hint-maxLines=\""+std::to_wstring(p.gapLines)+L"\"> </text>";
            TextPresentationAttribute(tag,L"hint-style",role == 0 ? p.primaryStyle : role == 1 ? p.secondaryStyle : p.badgeStyle);
            TextPresentationAttribute(tag,L"hint-wrap",p.wrap ? L"true" : L"false");
            TextPresentationAttribute(tag,L"hint-maxLines",std::to_wstring(role == 0 ? p.primaryLines : role == 1 ? p.secondaryLines : p.badgeLines));
            TextPresentationAttribute(tag,L"hint-align",p.align); ++role;
        }
        out += tag; pos = end + 1;
    }
    return out;
}
} }
