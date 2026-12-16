#pragma once

// Opt-in fitting of finished tile XML to a byte limit (Compatibility.PayloadLimit).
// Windows 11 build 26200 accepts notifications of up to 25,599 bytes. Microsoft
// documents 5 KB (WNS rejects anything above 5,000 bytes), and older Windows 10
// builds may enforce that. Nothing calls FitTileXml while the option is
// Disabled, so default output is unchanged.
// Pure C++17: no Windows, files, clocks, packages or notification calls.
#include <cstddef>
#include <string>
#include <vector>

namespace aip { namespace tile_payload {

// 5KB means 5,000 UTF-8 bytes of tile XML. The private transport header that
// aip::tile_notification::Encode adds is not part of what Windows stores.
inline constexpr std::size_t Limit5KB = 5000u;
// Text is never shortened below this many characters, ellipsis included.
inline constexpr std::size_t MinimumTextCap = 24u;

// The byte limit for a canonical policy value ("Disabled" or "5KB"); 0 is none.
inline std::size_t LimitBytes(const std::wstring& canonical) { return canonical == L"5KB" ? Limit5KB : 0u; }

// Size of the XML as Windows stores it. An unpaired surrogate counts as the
// three bytes of its replacement; ValidXmlText rejects it before delivery.
inline std::size_t XmlUtf8Bytes(const std::wstring& xml)
{
    std::size_t bytes = 0;
    for (std::size_t index = 0; index < xml.size(); ++index) {
        const auto point = static_cast<unsigned long>(xml[index]);
        if constexpr (sizeof(wchar_t) == 2) {
            if (point >= 0xd800 && point <= 0xdbff && index + 1 < xml.size()) {
                const auto low = static_cast<unsigned long>(xml[index + 1]);
                if (low >= 0xdc00 && low <= 0xdfff) { bytes += 4u; ++index; continue; }
            }
        }
        bytes += point <= 0x7f ? 1u : point <= 0x7ff ? 2u : point <= 0xffff ? 3u : 4u;
    }
    return bytes;
}

// What FitTileXml gave up, by stage. Every count is zero when nothing changed.
struct FitReport {
    std::size_t limit = 0, before = 0, after = 0;
    bool parsed = true;              // false: unreadable XML, returned unchanged
    std::size_t altTexts = 0;        // stage 1: alt attributes removed from images
    std::size_t decorations = 0;     // stage 2: row-gap images and blank text lines removed
    std::size_t textCap = 0;         // stage 3: characters kept per text (0 when none was cut)
    std::size_t textsShortened = 0;
    std::size_t rows = 0;            // stage 4: groups removed
    std::size_t bindings = 0;        // stage 5: bindings (tile sizes) removed
    bool Fits() const { return after <= limit; }
    bool Changed() const { return altTexts || decorations || textsShortened || rows || bindings; }
};

namespace detail {
inline bool Space(wchar_t c) { return c == L' ' || c == L'\t' || c == L'\r' || c == L'\n'; }
inline bool NameChar(wchar_t c)
{
    return c && !Space(c) && c != L'<' && c != L'>' && c != L'/' && c != L'=' && c != L'"' && c != L'\'';
}
inline bool Blank(const std::wstring& text)
{
    for (const auto c : text) if (!Space(c)) return false;
    return true;
}

// Every byte of the input is kept: an element holds its start tag and end tag
// verbatim, so writing an unchanged tree reproduces the input exactly.
struct Node {
    enum class Kind { Element, Text, Other };
    Kind kind = Kind::Text;
    std::wstring name;   // element name
    std::wstring raw;    // start tag of an element, or the verbatim text
    std::wstring close;  // end tag; empty when the element is self-closing
    std::vector<Node> children;
};

// Reads sibling nodes until the end tag of `parent` (left unread for the
// caller) or, at the top level, the end of the input. Fails on anything that
// is not well-formed.
inline bool ParseNodes(const std::wstring& xml, std::size_t& pos, const std::wstring* parent,
    std::vector<Node>& out, unsigned depth)
{
    if (depth > 64) return false;
    while (pos < xml.size()) {
        if (xml[pos] != L'<') {
            auto next = xml.find(L'<', pos);
            if (next == std::wstring::npos) next = xml.size();
            Node text; text.raw = xml.substr(pos, next - pos);
            out.push_back(std::move(text)); pos = next; continue;
        }
        if (xml.compare(pos, 2, L"</") == 0) {
            if (!parent) return false;
            std::size_t p = pos + 2; const auto start = p;
            while (p < xml.size() && NameChar(xml[p])) ++p;
            if (p - start != parent->size() || xml.compare(start, p - start, *parent) != 0) return false;
            while (p < xml.size() && Space(xml[p])) ++p;
            return p < xml.size() && xml[p] == L'>';
        }
        // Comments, CDATA, processing instructions and declarations are kept
        // as they are and never edited.
        static const wchar_t* const verbatim[][2] = {{L"<!--", L"-->"}, {L"<![CDATA[", L"]]>"}, {L"<?", L"?>"}, {L"<!", L">"}};
        bool other = false;
        for (const auto& kind : verbatim) {
            const std::wstring open = kind[0], close = kind[1];
            if (xml.compare(pos, open.size(), open) != 0) continue;
            const auto end = xml.find(close, pos + open.size());
            if (end == std::wstring::npos) return false;
            Node node; node.kind = Node::Kind::Other; node.raw = xml.substr(pos, end + close.size() - pos);
            out.push_back(std::move(node)); pos = end + close.size(); other = true; break;
        }
        if (other) continue;
        std::size_t p = pos + 1; const auto start = p;
        while (p < xml.size() && NameChar(xml[p])) ++p;
        if (p == start) return false;
        Node element; element.kind = Node::Kind::Element; element.name = xml.substr(start, p - start);
        wchar_t quote = 0;
        for (; p < xml.size(); ++p) {
            const auto c = xml[p];
            if (quote) { if (c == quote) quote = 0; }
            else if (c == L'"' || c == L'\'') quote = c;
            else if (c == L'<') return false;
            else if (c == L'>') break;
        }
        if (p >= xml.size()) return false;
        const bool selfClosing = xml[p - 1] == L'/';
        element.raw = xml.substr(pos, p + 1 - pos); pos = p + 1;
        if (!selfClosing) {
            if (!ParseNodes(xml, pos, &element.name, element.children, depth + 1)) return false;
            const auto end = xml.find(L'>', pos); // the end tag was checked above
            element.close = xml.substr(pos, end + 1 - pos); pos = end + 1;
        }
        out.push_back(std::move(element));
    }
    return parent == nullptr;
}

inline bool Parse(const std::wstring& xml, std::vector<Node>& document)
{
    document.clear(); std::size_t pos = 0;
    return ParseNodes(xml, pos, nullptr, document, 0);
}

struct Attribute { std::size_t begin = 0, end = 0; std::wstring name, value; };
// Attributes of a start tag. [begin, end) covers the whitespace before the
// name through the closing quote, so erasing it leaves a well-formed tag.
inline std::vector<Attribute> Attributes(const std::wstring& tag)
{
    std::vector<Attribute> result;
    std::size_t p = 1;
    while (p < tag.size() && NameChar(tag[p])) ++p;
    while (p < tag.size()) {
        Attribute attribute; attribute.begin = p;
        while (p < tag.size() && Space(tag[p])) ++p;
        const auto nameStart = p;
        while (p < tag.size() && NameChar(tag[p])) ++p;
        if (p == nameStart) break;
        attribute.name = tag.substr(nameStart, p - nameStart);
        while (p < tag.size() && Space(tag[p])) ++p;
        if (p >= tag.size() || tag[p] != L'=') break;
        ++p;
        while (p < tag.size() && Space(tag[p])) ++p;
        if (p >= tag.size() || (tag[p] != L'"' && tag[p] != L'\'')) break;
        const auto quote = tag[p]; const auto valueStart = ++p;
        const auto valueEnd = tag.find(quote, valueStart);
        if (valueEnd == std::wstring::npos) break;
        attribute.value = tag.substr(valueStart, valueEnd - valueStart);
        p = valueEnd + 1; attribute.end = p;
        result.push_back(std::move(attribute));
    }
    return result;
}

inline void AppendCodePoint(std::wstring& out, unsigned long point)
{
    if constexpr (sizeof(wchar_t) == 2) {
        if (point > 0xffff) {
            point -= 0x10000;
            out += static_cast<wchar_t>(0xd800 + (point >> 10));
            out += static_cast<wchar_t>(0xdc00 + (point & 0x3ff));
            return;
        }
    }
    out += static_cast<wchar_t>(point);
}

// An attribute value with the five predefined and numeric entities resolved.
inline std::wstring Unescape(const std::wstring& value)
{
    std::wstring out;
    for (std::size_t i = 0; i < value.size(); ++i) {
        const auto end = value[i] == L'&' ? value.find(L';', i + 1) : std::wstring::npos;
        if (end == std::wstring::npos || end - i > 12) { out += value[i]; continue; }
        const auto name = value.substr(i + 1, end - i - 1);
        if (name == L"amp") out += L'&';
        else if (name == L"lt") out += L'<';
        else if (name == L"gt") out += L'>';
        else if (name == L"quot") out += L'"';
        else if (name == L"apos") out += L'\'';
        else if (name.size() > 1 && name[0] == L'#') {
            const bool hex = name[1] == L'x' || name[1] == L'X';
            unsigned long point = 0; bool valid = name.size() > (hex ? 2u : 1u);
            for (std::size_t j = hex ? 2 : 1; j < name.size() && valid; ++j) {
                const auto c = name[j];
                const int digit = c >= L'0' && c <= L'9' ? c - L'0' : hex && c >= L'a' && c <= L'f' ? c - L'a' + 10 :
                    hex && c >= L'A' && c <= L'F' ? c - L'A' + 10 : -1;
                valid = digit >= 0 && point <= 0x10ffff;
                point = point * (hex ? 16u : 10u) + static_cast<unsigned long>(digit < 0 ? 0 : digit);
            }
            if (!valid || point == 0 || point > 0x10ffff || (point >= 0xd800 && point <= 0xdfff)) { out += value[i]; continue; }
            AppendCodePoint(out, point);
        } else { out += value[i]; continue; }
        i = end;
    }
    return out;
}

inline bool EntityCharacter(wchar_t c)
{
    return (c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || c == L'#';
}
// Where each character of escaped text starts. An entity (&amp;, &#x2026;) or
// a surrogate pair counts as one character.
inline std::vector<std::size_t> Characters(const std::wstring& text)
{
    std::vector<std::size_t> starts;
    for (std::size_t i = 0; i < text.size();) {
        starts.push_back(i);
        if (text[i] == L'&') {
            const auto end = text.find(L';', i + 1);
            bool entity = end != std::wstring::npos && end > i + 1 && end - i <= 32;
            for (std::size_t j = i + 1; entity && j < end; ++j) entity = EntityCharacter(text[j]);
            i = entity ? end + 1 : i + 1; continue;
        }
        if constexpr (sizeof(wchar_t) == 2) {
            if (text[i] >= 0xd800 && text[i] <= 0xdbff && i + 1 < text.size() &&
                text[i + 1] >= 0xdc00 && text[i + 1] <= 0xdfff) { i += 2; continue; }
        }
        ++i;
    }
    return starts;
}

inline bool TrailingSpace(wchar_t c) { return Space(c) || c == 0x00a0 || c == 0x3000; }
// Text longer than `cap` characters becomes its first cap-1 characters, less
// trailing whitespace, plus an ellipsis. A cut that would not save bytes (a
// short ASCII overrun pays three bytes for the ellipsis) keeps the text.
inline std::wstring CappedText(const std::wstring& text, std::size_t cap)
{
    if (!cap) return text;
    const auto starts = Characters(text);
    if (starts.size() <= cap) return text;
    auto end = starts[cap - 1];
    while (end > 0 && TrailingSpace(text[end - 1])) --end;
    auto cut = text.substr(0, end) + L"\u2026";
    return XmlUtf8Bytes(cut) < XmlUtf8Bytes(text) ? cut : text;
}

// The content of a <text> element that can be shortened, or null.
inline const Node* TextContent(const Node& node)
{
    return node.kind == Node::Kind::Element && node.name == L"text" && node.children.size() == 1 &&
        node.children[0].kind == Node::Kind::Text ? &node.children[0] : nullptr;
}

inline void Write(const Node& node, std::size_t cap, std::wstring& out)
{
    out += node.raw;
    if (node.kind != Node::Kind::Element) return;
    if (const auto* content = cap ? TextContent(node) : nullptr) out += CappedText(content->raw, cap);
    else for (const auto& child : node.children) Write(child, cap, out);
    out += node.close;
}
inline std::size_t Measure(const Node& node, std::size_t cap)
{
    std::size_t bytes = XmlUtf8Bytes(node.raw);
    if (node.kind != Node::Kind::Element) return bytes;
    bytes += XmlUtf8Bytes(node.close);
    if (const auto* content = cap ? TextContent(node) : nullptr) return bytes + XmlUtf8Bytes(CappedText(content->raw, cap));
    for (const auto& child : node.children) bytes += Measure(child, cap);
    return bytes;
}
inline std::size_t Measure(const std::vector<Node>& nodes, std::size_t cap)
{
    std::size_t bytes = 0;
    for (const auto& node : nodes) bytes += Measure(node, cap);
    return bytes;
}

// Removes children[index] and the indentation before it. Returns the index of
// the sibling that followed it.
inline std::size_t RemoveChild(std::vector<Node>& children, std::size_t index)
{
    children.erase(children.begin() + static_cast<std::ptrdiff_t>(index));
    if (index > 0 && children[index - 1].kind == Node::Kind::Text && Blank(children[index - 1].raw)) {
        children.erase(children.begin() + static_cast<std::ptrdiff_t>(index - 1));
        return index - 1;
    }
    return index;
}

// Stage 1: alternate text on every image.
inline std::size_t RemoveAlt(std::vector<Node>& nodes)
{
    std::size_t removed = 0;
    for (auto& node : nodes) {
        if (node.kind != Node::Kind::Element) continue;
        if (node.name == L"image") {
            const auto attributes = Attributes(node.raw);
            for (auto attribute = attributes.rbegin(); attribute != attributes.rend(); ++attribute)
                if (attribute->name == L"alt") { node.raw.erase(attribute->begin, attribute->end - attribute->begin); ++removed; }
        }
        removed += RemoveAlt(node.children);
    }
    return removed;
}

inline bool DecorativeImage(const Node& node, const std::vector<std::wstring>& uris)
{
    if (node.kind != Node::Kind::Element || node.name != L"image" || uris.empty()) return false;
    for (const auto& attribute : Attributes(node.raw)) {
        if (attribute.name != L"src") continue;
        const auto source = Unescape(attribute.value);
        for (const auto& uri : uris) if (!uri.empty() && source == uri) return true;
    }
    return false;
}
// A blank line: a <text> element with no content, or only whitespace.
inline bool BlankText(const Node& node)
{
    if (node.kind != Node::Kind::Element || node.name != L"text") return false;
    for (const auto& child : node.children) if (child.kind != Node::Kind::Text || !Blank(child.raw)) return false;
    return true;
}
// Stage 2: row-gap images and blank text lines, wherever they are.
inline std::size_t RemoveDecoration(std::vector<Node>& nodes, const std::vector<std::wstring>& uris)
{
    std::size_t removed = 0;
    for (std::size_t index = 0; index < nodes.size();) {
        auto& node = nodes[index];
        if (DecorativeImage(node, uris) || BlankText(node)) { index = RemoveChild(nodes, index); ++removed; continue; }
        if (node.kind == Node::Kind::Element && node.name != L"text") removed += RemoveDecoration(node.children, uris);
        ++index;
    }
    return removed;
}

inline void LongestText(const std::vector<Node>& nodes, std::size_t& longest)
{
    for (const auto& node : nodes) {
        if (const auto* content = TextContent(node)) {
            const auto length = Characters(content->raw).size();
            if (length > longest) longest = length;
        } else if (node.kind == Node::Kind::Element) LongestText(node.children, longest);
    }
}
inline std::size_t ShortenedTexts(const std::vector<Node>& nodes, std::size_t cap)
{
    std::size_t count = 0;
    for (const auto& node : nodes) {
        if (const auto* content = TextContent(node)) count += CappedText(content->raw, cap) != content->raw ? 1u : 0u;
        else if (node.kind == Node::Kind::Element) count += ShortenedTexts(node.children, cap);
    }
    return count;
}
// Stage 3: the largest cap, not below MinimumTextCap, that fits; 0 when even
// MinimumTextCap does not. Assumes the uncapped document does not fit. Shorter
// caps never produce more bytes, so a binary search finds it.
inline std::size_t LargestFittingCap(const std::vector<Node>& nodes, std::size_t limit)
{
    std::size_t longest = 0; LongestText(nodes, longest);
    if (longest <= MinimumTextCap || Measure(nodes, MinimumTextCap) > limit) return 0;
    std::size_t low = MinimumTextCap, high = longest - 1;
    while (low < high) {
        const auto middle = low + (high - low + 1) / 2;
        if (Measure(nodes, middle) <= limit) low = middle; else high = middle - 1;
    }
    return low;
}

struct Place { std::vector<Node>* siblings; std::size_t index; };
inline void FindBindings(std::vector<Node>& nodes, std::vector<Place>& out)
{
    for (std::size_t index = 0; index < nodes.size(); ++index) {
        if (nodes[index].kind != Node::Kind::Element) continue;
        if (nodes[index].name == L"binding") out.push_back({&nodes, index});
        else FindBindings(nodes[index].children, out);
    }
}
inline bool IsGroup(const Node& node) { return node.kind == Node::Kind::Element && node.name == L"group"; }
// Stage 4: the last <group> directly inside the binding with the most bytes,
// among bindings that would keep at least one group.
inline bool DropRow(std::vector<Node>& nodes)
{
    std::vector<Place> bindings; FindBindings(nodes, bindings);
    Node* largest = nullptr; std::size_t largestBytes = 0;
    for (const auto& place : bindings) {
        auto& binding = (*place.siblings)[place.index];
        std::size_t groups = 0;
        for (const auto& child : binding.children) if (IsGroup(child)) ++groups;
        if (groups < 2) continue;
        const auto bytes = Measure(binding, 0);
        if (!largest || bytes > largestBytes) { largest = &binding; largestBytes = bytes; }
    }
    if (!largest) return false;
    for (auto index = largest->children.size(); index-- > 0;)
        if (IsGroup(largest->children[index])) { RemoveChild(largest->children, index); return true; }
    return false;
}
// Stage 5: the largest binding, while more than one remains.
inline bool DropBinding(std::vector<Node>& nodes)
{
    std::vector<Place> bindings; FindBindings(nodes, bindings);
    if (bindings.size() < 2) return false;
    std::size_t largest = 0, largestBytes = 0;
    for (std::size_t index = 0; index < bindings.size(); ++index) {
        const auto bytes = Measure((*bindings[index].siblings)[bindings[index].index], 0);
        if (!index || bytes > largestBytes) { largest = index; largestBytes = bytes; }
    }
    RemoveChild(*bindings[largest].siblings, bindings[largest].index);
    return true;
}
} // namespace detail

// Returns `xml` unchanged when it is within `limit` UTF-8 bytes. Otherwise each
// stage runs only while the XML is still over the limit, cheapest loss first:
//   1. remove alt="..." from every <image>;
//   2. remove decoration: <image> elements whose src is in decorativeImageUris
//      (the game row gaps) and <text> elements holding only whitespace;
//   3. shorten every <text> longer than the largest cap N (at least 24
//      characters) that fits, to N-1 characters plus an ellipsis;
//   4. remove the last direct <group> of the largest binding that has two or
//      more, then retry stage 3, so text is cut no more than the kept rows need;
//   5. remove the largest binding while more than one remains, retrying stage 3;
//   6. still over: return the smallest result. report.Fits() is false and the
//      caller logs a warning; some content (a long activation link) cannot shrink.
// The result is never larger than the input, and fitting it again changes nothing.
inline std::wstring FitTileXml(const std::wstring& xml, std::size_t limit,
    const std::vector<std::wstring>& decorativeImageUris, FitReport& report)
{
    report = {}; report.limit = limit;
    report.before = report.after = XmlUtf8Bytes(xml);
    if (report.before <= limit) return xml;
    std::vector<detail::Node> document;
    if (!detail::Parse(xml, document)) { report.parsed = false; return xml; }
    const auto finish = [&](std::size_t cap) {
        std::wstring out;
        for (const auto& node : document) detail::Write(node, cap, out);
        report.textsShortened = cap ? detail::ShortenedTexts(document, cap) : 0u;
        report.textCap = report.textsShortened ? cap : 0u;
        report.after = XmlUtf8Bytes(out);
        return out;
    };
    report.altTexts = detail::RemoveAlt(document);
    if (detail::Measure(document, 0) > limit) report.decorations = detail::RemoveDecoration(document, decorativeImageUris);
    for (;;) {
        if (detail::Measure(document, 0) <= limit) return finish(0);
        if (const auto cap = detail::LargestFittingCap(document, limit)) return finish(cap);
        if (detail::DropRow(document)) ++report.rows;
        else if (detail::DropBinding(document)) ++report.bindings;
        else return finish(MinimumTextCap);
    }
}

// What was given up, for the log: "10 image descriptions, 7 spacers removed".
inline std::wstring DescribeFit(const FitReport& report)
{
    std::wstring text;
    const auto add = [&](std::size_t count, const wchar_t* one, const wchar_t* many, const std::wstring& suffix) {
        if (!count) return;
        if (!text.empty()) text += L"; ";
        text += std::to_wstring(count) + L" " + (count == 1 ? one : many) + suffix;
    };
    add(report.altTexts, L"image description removed", L"image descriptions removed", {});
    add(report.decorations, L"spacer removed", L"spacers removed", {});
    add(report.textsShortened, L"text shortened", L"texts shortened", L" to " + std::to_wstring(report.textCap) + L" characters");
    add(report.rows, L"row removed", L"rows removed", {});
    add(report.bindings, L"tile size removed", L"tile sizes removed", {});
    if (!report.parsed) text += std::wstring(text.empty() ? L"" : L"; ") + L"the XML could not be read, so nothing was removed";
    return text.empty() ? std::wstring(L"nothing removed") : text;
}
} }
