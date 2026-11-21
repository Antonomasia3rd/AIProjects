// Portable checks for the opt-in tile payload limit (Compatibility.PayloadLimit).
// No Windows APIs. `--dump <directory>` also writes every fitted sample as UTF-8
// so a real XML parser can read them once.
#include "../dependencies/tile_payload_limit.h"
#include "../dependencies/tile_notification_payload.h"
#include "fixtures/GenshinTilePayload.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace payload = aip::tile_payload;
namespace detail = aip::tile_payload::detail;
static int checks = 0;
static void Check(bool condition, const char* label) {
    ++checks;
    if (!condition) throw std::runtime_error(label);
}

static std::size_t Bytes(const std::wstring& text) { return payload::XmlUtf8Bytes(text); }
static std::size_t Count(const std::wstring& text, const std::wstring& part) {
    std::size_t count = 0;
    for (auto at = text.find(part); at != std::wstring::npos; at = text.find(part, at + part.size())) ++count;
    return count;
}
static bool Contains(const std::wstring& text, const std::wstring& part) { return text.find(part) != std::wstring::npos; }
static std::string Utf8(const std::wstring& text) {
    std::string out;
    for (std::size_t i = 0; i < text.size(); ++i) {
        auto point = static_cast<unsigned long>(text[i]);
        if constexpr (sizeof(wchar_t) == 2) {
            if (point >= 0xd800 && point <= 0xdbff && i + 1 < text.size()) {
                const auto low = static_cast<unsigned long>(text[i + 1]);
                if (low >= 0xdc00 && low <= 0xdfff) { point = 0x10000 + ((point - 0xd800) << 10) + (low - 0xdc00); ++i; }
            }
        }
        if (point < 0x80) out += static_cast<char>(point);
        else if (point < 0x800) { out += static_cast<char>(0xc0 | (point >> 6)); out += static_cast<char>(0x80 | (point & 0x3f)); }
        else if (point < 0x10000) {
            out += static_cast<char>(0xe0 | (point >> 12)); out += static_cast<char>(0x80 | ((point >> 6) & 0x3f));
            out += static_cast<char>(0x80 | (point & 0x3f));
        } else {
            out += static_cast<char>(0xf0 | (point >> 18)); out += static_cast<char>(0x80 | ((point >> 12) & 0x3f));
            out += static_cast<char>(0x80 | ((point >> 6) & 0x3f)); out += static_cast<char>(0x80 | (point & 0x3f));
        }
    }
    return out;
}

// One <tile> root, readable by the header's parser, valid for the transport,
// and every entity complete.
static bool WellFormed(const std::wstring& xml) {
    std::vector<detail::Node> document;
    std::wstring error;
    if (!detail::Parse(xml, document) || !aip::tile_notification::ValidXmlText(xml, error)) return false;
    std::size_t roots = 0;
    for (const auto& node : document) {
        if (node.kind == detail::Node::Kind::Element) { ++roots; if (node.name != L"tile") return false; }
        else if (node.kind == detail::Node::Kind::Text && !detail::Blank(node.raw)) return false;
    }
    for (auto at = xml.find(L'&'); at != std::wstring::npos; at = xml.find(L'&', at + 1)) {
        const auto end = xml.find(L';', at);
        if (end == std::wstring::npos) return false;
        const auto name = xml.substr(at + 1, end - at - 1);
        bool known = name == L"amp" || name == L"lt" || name == L"gt" || name == L"quot" || name == L"apos";
        if (!known && name.size() > 1 && name[0] == L'#') {
            const bool hex = name[1] == L'x';
            known = name.size() > (hex ? 2u : 1u);
            for (std::size_t i = hex ? 2 : 1; known && i < name.size(); ++i)
                known = (name[i] >= L'0' && name[i] <= L'9') || (hex && ((name[i] >= L'a' && name[i] <= L'f') || (name[i] >= L'A' && name[i] <= L'F')));
        }
        if (!known) return false;
    }
    return roots == 1;
}
static bool NoBlankLines(const std::wstring& xml) {
    std::size_t start = 0;
    for (;;) {
        const auto end = xml.find(L"\r\n", start);
        if (detail::Blank(xml.substr(start, end == std::wstring::npos ? std::wstring::npos : end - start))) return false;
        if (end == std::wstring::npos) return true;
        start = end + 2;
    }
}

static std::vector<std::pair<std::string, std::wstring>> samples;
// Fits, then checks what holds for every result: honest sizes, never larger,
// well-formed, within the limit unless reported otherwise, and stable.
static std::wstring Fit(const std::string& name, const std::wstring& xml, std::size_t limit,
    const std::vector<std::wstring>& decorative, payload::FitReport& report) {
    const auto fitted = payload::FitTileXml(xml, limit, decorative, report);
    Check(report.limit == limit && report.before == Bytes(xml) && report.after == Bytes(fitted) && Utf8(fitted).size() == report.after,
        "the report states the limit and the UTF-8 sizes before and after");
    Check(report.after <= report.before, "a fitted payload is never larger than its input");
    Check(report.Fits() == (report.after <= limit), "the report says whether the payload fits");
    Check(WellFormed(fitted), "a fitted payload stays one well-formed tile with complete entities and characters");
    payload::FitReport again;
    Check(payload::FitTileXml(fitted, limit, decorative, again) == fitted && !again.Changed(), "fitting a fitted payload again changes nothing");
    samples.push_back({std::to_string(samples.size() + 1) + "-" + name, fitted});
    return fitted;
}

static const std::wstring GapUri = L"ms-appx:///Assets/GameRows/v1/Gap-290x6.png";
static const std::vector<std::wstring> GameGaps{GapUri};
static std::wstring GameRow(int row, bool alt, const std::wstring& title = {}) {
    const auto name = title.empty() ? L"Resource " + std::to_wstring(row) : title;
    return L"<group><subgroup hint-weight=\"91\" hint-textStacking=\"top\"><text hint-style=\"base\" hint-wrap=\"true\" hint-maxLines=\"2\">" + name +
        L"</text><text hint-style=\"captionSubtle\" hint-wrap=\"true\" hint-maxLines=\"1\">" + std::to_wstring(row * 40) +
        L"/200</text></subgroup><subgroup hint-weight=\"9\" hint-textStacking=\"center\"><image src=\"ms-appx:///Assets/NotesRows/v1/row-" +
        std::to_wstring(row) + L".png\"" + (alt ? L" alt=\"" + name + L"\"" : std::wstring{}) + L" hint-removeMargin=\"true\"/></subgroup></group>";
}
static std::wstring GameBinding(const wchar_t* name, int rows, bool gaps, bool alt, const std::wstring& header = {}) {
    std::wstring xml = L"<binding template=\"" + std::wstring(name) + L"\" hint-textStacking=\"top\">";
    if (!header.empty()) xml += L"<text hint-style=\"captionSubtle\" hint-wrap=\"true\" hint-maxLines=\"2\">" + header + L"</text>";
    for (int row = 1; row <= rows; ++row) {
        if (row > 1 && gaps) xml += L"<image src=\"" + GapUri + L"\" hint-removeMargin=\"true\"/>";
        xml += GameRow(row, alt);
    }
    return xml + L"</binding>";
}
static std::wstring Tile(const std::wstring& bindings) {
    return L"<tile>\r\n  <visual branding=\"nameAndLogo\" arguments=\"--tile-setup genshin-0123456789abcdef\">\r\n" + bindings + L"  </visual>\r\n</tile>";
}
static std::wstring GameTile(int medium, int wide, int large, bool gaps, bool alt, const std::wstring& header = {}) {
    return Tile(GameBinding(L"TileMedium", medium, gaps, alt, header) + GameBinding(L"TileWide", wide, gaps, alt, header) +
        GameBinding(L"TileLarge", large, gaps, alt, header));
}
static std::wstring Repeat(const std::wstring& text, std::size_t times) {
    std::wstring out;
    for (std::size_t i = 0; i < times; ++i) out += text;
    return out;
}
static std::wstring RssTile(const std::wstring& summaryUnit, std::size_t repeats) {
    std::wstring bindings;
    for (const auto* name : {L"TileMedium", L"TileWide", L"TileLarge"}) {
        bindings += L"<binding template=\"" + std::wstring(name) + L"\" hint-textStacking=\"top\">";
        for (int item = 1; item <= 3; ++item) {
            if (item > 1) bindings += L"<text hint-style=\"caption\" hint-minLines=\"1\" hint-maxLines=\"1\"> </text>";
            bindings += L"<group><subgroup><text hint-style=\"base\" hint-wrap=\"true\" hint-maxLines=\"2\">Headline " + std::to_wstring(item) +
                L" about the news</text><text hint-style=\"captionSubtle\" hint-wrap=\"true\" hint-maxLines=\"2\">" +
                Repeat(summaryUnit, repeats) + L"</text></subgroup></group>";
        }
        bindings += L"</binding>";
    }
    return Tile(bindings);
}
// Older builders indent with CRLF and use Windows 8.1 preset templates.
static std::wstring IndentedTile(const std::wstring& line) {
    std::wstring xml = L"<tile>\r\n  <visual version=\"4\" branding=\"name\">\r\n";
    for (const auto* name : {L"TileSquare150x150PeekImageAndText04", L"TileWide310x150ImageAndText02", L"TileSquare310x310ImageAndText02"}) {
        xml += L"    <binding template=\"" + std::wstring(name) + L"\">\r\n";
        xml += L"      <image id=\"1\" src=\"ms-appx:///Assets/LiveWideTile.png\" alt=\"Desktop wallpaper\"/>\r\n";
        for (int text = 1; text <= 2; ++text) xml += L"      <text id=\"" + std::to_wstring(text) + L"\">" + line + L"</text>\r\n";
        xml += L"    </binding>\r\n";
    }
    return xml + L"  </visual>\r\n</tile>";
}
// The document a fit works on after stages 1 and 2, for checking stage 3.
static std::vector<detail::Node> Undecorated(const std::wstring& xml, const std::vector<std::wstring>& decorative) {
    std::vector<detail::Node> document;
    Check(detail::Parse(xml, document), "stage fixture parses");
    detail::RemoveAlt(document); detail::RemoveDecoration(document, decorative);
    return document;
}

static void TestMeasurementAndReading() {
    Check(payload::XmlUtf8Bytes(L"<a>é€</a>") == 12u && payload::XmlUtf8Bytes(L"\U0001f600") == 4u &&
        payload::XmlUtf8Bytes(std::wstring(1, static_cast<wchar_t>(0xd83d))) == 3u && payload::XmlUtf8Bytes(L"") == 0u,
        "payload size counts UTF-8 bytes for two, three and four byte characters, and a lone surrogate as its replacement");
    Check(payload::Limit5KB == 5000u && payload::Limit5KB < aip::tile_notification::MaximumXmlUtf8Bytes &&
        payload::LimitBytes(L"5KB") == 5000u && payload::LimitBytes(L"Disabled") == 0u && payload::LimitBytes(L"") == 0u,
        "5KB is 5,000 bytes of tile XML, far below the transport bound, and Disabled is no limit");
    const std::vector<std::wstring> readable{
        GenshinFiveRowTileXml, IndentedTile(L"Tom &amp; Jerry"), RssTile(L"Q&amp;A ", 3),
        L"\xfeff<?xml version=\"1.0\"?>\r\n<!-- comment --><tile a='1' b=\"x/>y\"><visual><binding><![CDATA[<raw>]]><text/></binding></visual></tile>\r\n"};
    for (const auto& xml : readable) {
        std::vector<detail::Node> document; std::wstring written;
        Check(detail::Parse(xml, document), "builder, indented, declared and commented XML is readable");
        for (const auto& node : document) detail::Write(node, 0, written);
        Check(written == xml && detail::Measure(document, 0) == Bytes(xml), "reading and writing an unchanged document reproduces every byte");
    }
    std::vector<detail::Node> document;
    for (const auto* broken : {L"<tile><visual></tile>", L"<tile><visual>", L"<tile a=\"1></tile>", L"</tile>", L"<tile><!-- open</tile>", L"<>"})
        Check(!detail::Parse(broken, document), "mismatched, unclosed or truncated XML is refused rather than edited");
}

static void TestUnderLimit() {
    const std::wstring genshin = GenshinFiveRowTileXml;
    for (const auto limit : {GenshinFiveRowTileXmlBytes, GenshinFiveRowTileXmlBytes + 1, std::size_t{25599}}) {
        payload::FitReport report;
        const auto fitted = Fit("under-limit", genshin, limit, GameGaps, report);
        Check(fitted == genshin && !report.Changed() && report.parsed && report.Fits() && report.before == report.after &&
            report.textCap == 0 && payload::DescribeFit(report) == L"nothing removed",
            "a payload at or under the limit is returned byte-identical with an empty report");
    }
    payload::FitReport report;
    Check(payload::FitTileXml(L"<tile><unclosed>", 100, {}, report) == L"<tile><unclosed>" && report.parsed && !report.Changed(),
        "a payload under the limit is never read, even when malformed");
}

static void TestGenshinPayload() {
    const std::wstring xml = GenshinFiveRowTileXml;
    Check(Bytes(xml) == 5520u && GenshinFiveRowTileXmlBytes == 5520u && WellFormed(xml), "the saved Genshin notification is 5,520 well-formed bytes");
    Check(Count(xml, L" alt=\"") == 10 && Count(xml, L"Assets/GameRows/v1/Gap-") == 7 && Count(xml, L"<group>") == 10 && Count(xml, L"<binding ") == 3,
        "the saved Genshin notification has ten illustrated rows across three sizes with seven row gaps");
    const std::vector<std::wstring> gaps{L"ms-appx:///Assets/GameRows/v1/Gap-130x6.png", L"ms-appx:///Assets/GameRows/v1/Gap-290x6.png",
        L"ms-appx:///Assets/GameRows/v1/Gap-290x2.png"};
    payload::FitReport report;
    const auto fitted = Fit("genshin-5KB", xml, payload::Limit5KB, gaps, report);
    Check(report.Fits() && report.after <= 5000u && report.altTexts == 10 && report.decorations == 7 && report.textsShortened == 0 &&
        report.rows == 0 && report.bindings == 0, "the saved Genshin notification fits 5KB by giving up alternate text and row gaps only");
    bool rows = true;
    for (const auto* label : {L">Resin 200/200</text>", L">Commissions</text>", L">Expeditions ready</text>", L">Realm</text>", L">Weekly Bosses</text>",
        L">2000/2000</text>", L"notes-genshin-weekly_boss.png", L"notes-genshin-realm.png"}) rows = rows && Contains(fitted, label);
    Check(rows && Count(fitted, L"<group>") == 10 && Count(fitted, L"<binding ") == 3 && Count(fitted, L"notes-genshin-") == 10 &&
        !Contains(fitted, L" alt=") && !Contains(fitted, L"GameRows/v1/Gap-") && Contains(fitted, L"--tile-setup genshin-0123456789abcdef") &&
        Contains(fitted, L"hint-textStacking=\"top\"") && Contains(fitted, L"hint-align=\"left\""),
        "every row, icon, size, activation argument and layout hint of the Genshin notification survives");
    Check(payload::DescribeFit(report) == L"10 image descriptions removed; 7 spacers removed", "the log names what the Genshin notification gave up");
    std::cout << "Saved Genshin notification: " << report.before << " -> " << report.after << " bytes for the 5KB limit\n";
}

static void TestStagesInOrder() {
    const auto full = GameTile(2, 3, 5, true, true), noAlt = GameTile(2, 3, 5, true, false), plain = GameTile(2, 3, 5, false, false);
    payload::FitReport report;
    // Stage 1 alone: one byte over.
    auto fitted = Fit("stage1-alt", full, Bytes(full) - 1, GameGaps, report);
    Check(fitted == noAlt && report.altTexts == 10 && report.decorations == 0 && report.textsShortened == 0 && report.rows == 0 && report.bindings == 0,
        "stage 1 removes alternate text first and leaves gaps and rows when that is enough");
    // Stage 2: alternate text is one byte short of enough.
    fitted = Fit("stage2-decoration", full, Bytes(noAlt) - 1, GameGaps, report);
    Check(fitted == plain && report.altTexts == 10 && report.decorations == 7 && report.textsShortened == 0 && report.rows == 0,
        "stage 2 removes the row-gap images only after alternate text, and keeps every row");
    auto spaced = Tile(L"<binding template=\"TileLarge\"><text hint-style=\"caption\" hint-minLines=\"1\" hint-maxLines=\"1\"> </text>" + GameRow(1, false) +
        L"<text/><text>\r\n</text>" + GameRow(2, false) + L"<image src=\"ms-appx:///Assets/Other.png\"/><image placement=\"background\" src=\"ms-appx:///Assets/LiveLargeTile.png\"/></binding>");
    fitted = Fit("stage2-blank-lines", spaced, Bytes(spaced) - 1, GameGaps, report);
    Check(report.decorations == 3 && !Contains(fitted, L"> </text>") && !Contains(fitted, L"<text/>") && Contains(fitted, L"Assets/Other.png") &&
        Contains(fitted, L"placement=\"background\"") && Count(fitted, L"<group>") == 2,
        "blank and empty text lines are decoration, while other images and the background stay");
    // Stage 3: RSS keeps every headline and loses summary text.
    const auto rss = RssTile(L"Markets rally as Q&amp;A sessions continue; analysts expect more. ", 9);
    fitted = Fit("stage3-text", rss, payload::Limit5KB, GameGaps, report);
    Check(Bytes(rss) > 5000u && report.Fits() && report.decorations == 6 && report.textsShortened == 9 && report.textCap > payload::MinimumTextCap &&
        report.rows == 0 && report.bindings == 0 && Count(fitted, L"…</text>") == 9,
        "stage 3 shortens the nine summaries before any headline row is removed");
    for (int item = 1; item <= 3; ++item)
        Check(Count(fitted, L">Headline " + std::to_wstring(item) + L" about the news</text>") == 3, "every RSS headline survives text shortening whole");
    const auto undecorated = Undecorated(rss, GameGaps);
    Check(detail::Measure(undecorated, report.textCap) <= 5000u && detail::Measure(undecorated, report.textCap + 1) > 5000u,
        "stage 3 keeps the most text that fits: one more character per text would not");
    // Stage 4: short text cannot help, so the largest binding loses its last row.
    fitted = Fit("stage4-one-row", full, Bytes(plain) - 1, GameGaps, report);
    Check(fitted == GameTile(2, 3, 4, false, false) && report.rows == 1 && report.textsShortened == 0 && report.bindings == 0,
        "stage 4 removes the last row of the largest binding after alternate text and gaps");
    fitted = Fit("stage4-rows", full, Bytes(GameTile(2, 3, 3, false, false)), GameGaps, report);
    Check(fitted == GameTile(2, 3, 3, false, false) && report.rows == 2, "rows are removed one at a time from whichever binding is largest");
    fitted = Fit("stage4-all-rows", full, Bytes(GameTile(1, 1, 1, false, false)), GameGaps, report);
    Check(fitted == GameTile(1, 1, 1, false, false) && report.rows == 7 && report.bindings == 0, "no binding loses its only row");
    // Stage 4 then 3: after rows go, text is cut no more than the kept rows need.
    const auto header = Repeat(L"Refresh delayed: the account service rejected this request. ", 3);
    const auto delayed = GameTile(2, 3, 5, true, true, header), oneRowLess = GameTile(2, 3, 4, false, false, header);
    fitted = Fit("stage4-short-header", delayed, Bytes(oneRowLess) + 100, GameGaps, report);
    Check(report.Fits() && report.rows == 0 && report.textsShortened == 3 && report.textCap > payload::MinimumTextCap,
        "a long freshness header is shortened instead of removing a row when that is enough");
    const auto delayedLimit = Bytes(oneRowLess) - 300;
    fitted = Fit("stage4-then-text", delayed, delayedLimit, GameGaps, report);
    std::vector<detail::Node> kept; std::wstring expected;
    Check(detail::Parse(oneRowLess, kept), "the one-row-less document parses");
    for (const auto& node : kept) detail::Write(node, report.textCap, expected);
    Check(report.Fits() && report.rows == 1 && report.textsShortened == 3 && report.textCap > payload::MinimumTextCap && fitted == expected &&
        detail::Measure(kept, report.textCap + 1) > delayedLimit,
        "when even the shortest text cannot fit, a row goes and the header keeps the most text the remaining rows allow");
    // Stage 5: one row per binding, so the largest binding goes.
    const auto singles = Tile(GameBinding(L"TileMedium", 1, false, false) + GameBinding(L"TileWide", 1, false, false) +
        L"<binding template=\"TileLarge\" hint-textStacking=\"top\">" + GameRow(1, false, L"Resin and stamina") + L"<text>Ready</text><text>Today</text></binding>");
    const auto twoSizes = Tile(GameBinding(L"TileMedium", 1, false, false) + GameBinding(L"TileWide", 1, false, false));
    fitted = Fit("stage5-binding", singles, Bytes(twoSizes), GameGaps, report);
    Check(fitted == twoSizes && report.bindings == 1 && report.rows == 0, "stage 5 removes the largest binding when no binding has a spare row");
    // Stage 6: nothing more can go.
    fitted = Fit("stage6-impossible", delayed, 0, GameGaps, report);
    payload::FitReport tiny;
    Check(!report.Fits() && report.parsed && report.bindings == 2 && Count(fitted, L"<binding ") == 1 && Count(fitted, L"<group>") == 1 &&
        report.textCap == payload::MinimumTextCap && payload::FitTileXml(delayed, 1, GameGaps, tiny) == fitted && !tiny.Fits(),
        "an impossible limit returns the smallest result: one size, one row, text at the minimum, and reports failure");
    for (std::size_t limit = 0; limit <= Bytes(delayed) + 100; limit += 97) {
        payload::FitReport any;
        Check(Bytes(payload::FitTileXml(delayed, limit, GameGaps, any)) >= report.after, "no limit produces a smaller result than the impossible one");
    }
    const auto unshrinkable = Tile(GameBinding(L"TileMedium", 1, false, false)).replace(Tile(L"").find(L"--tile-setup"), 0, std::wstring(6000, L'a'));
    fitted = Fit("stage6-arguments", unshrinkable, payload::Limit5KB, GameGaps, report);
    Check(!report.Fits() && Contains(fitted, std::wstring(6000, L'a')) && !report.Changed(), "a long activation link is never edited and is reported as over the limit");
}

static void TestEntitiesSurrogatesAndIndentation() {
    const auto ampersands = Repeat(L"&amp;", 30), ellipses = Repeat(L"&#x2026;", 30), faces = Repeat(L"\U0001f600", 30);
    Check(detail::Characters(ampersands).size() == 30 && detail::Characters(ellipses).size() == 30 && detail::Characters(faces).size() == 30,
        "an entity and a surrogate pair each count as one character");
    Check(detail::CappedText(ampersands, 24) == Repeat(L"&amp;", 23) + L"…" && detail::CappedText(ellipses, 24) == Repeat(L"&#x2026;", 23) + L"…" &&
        detail::CappedText(faces, 24) == Repeat(L"\U0001f600", 23) + L"…", "a cut keeps whole entities and whole surrogate pairs");
    Check(detail::CappedText(L"Weekly bosses defeated   and more text after", 24) == L"Weekly bosses defeated…",
        "trailing whitespace is trimmed before the ellipsis");
    Check(detail::CappedText(std::wstring(25, L'x'), 24) == std::wstring(25, L'x') && detail::CappedText(std::wstring(26, L'x'), 24) == std::wstring(26, L'x') &&
        detail::CappedText(std::wstring(27, L'x'), 24) == std::wstring(23, L'x') + L"…" && detail::CappedText(std::wstring(24, L'x'), 24) == std::wstring(24, L'x'),
        "a cut that would not save bytes keeps the text, and text at the cap is untouched");
    Check(detail::CappedText(L"AT&T &unknown text that runs past the cap", 24) == L"AT&T &unknown text that…", "a bare ampersand counts as one character");
    const auto mixed = RssTile(L"日本語の要約 &amp; \U0001f600 &lt;b&gt; café &#x2026; ", 14);
    payload::FitReport report;
    auto fitted = Fit("entities-surrogates", mixed, payload::Limit5KB, {}, report);
    Check(Bytes(mixed) > 5000u && report.Fits() && report.textsShortened == 9 && report.rows == 0, "CJK, emoji and entity text fits 5KB by shortening alone");
    const auto indented = IndentedTile(Repeat(L"Desktop &amp; Lock screen \U0001f5bc ", 12));
    fitted = Fit("indented-text", indented, 2500, {}, report);
    Check(report.Fits() && report.altTexts == 3 && report.textsShortened == 6 && report.bindings == 0 && NoBlankLines(fitted) &&
        Count(fitted, L"\r\n    <binding ") == 3 && Count(fitted, L"\r\n      <text id=") == 6 && Contains(fitted, L"\r\n    </binding>\r\n  </visual>\r\n</tile>"),
        "CRLF-indented Windows 8.1 preset XML keeps its indentation while text is shortened");
    fitted = Fit("indented-sizes", indented, 700, {}, report);
    Check(report.Fits() && report.bindings >= 1 && NoBlankLines(fitted) && Count(fitted, L"<binding ") == 3 - report.bindings &&
        Count(fitted, L"\r\n    <binding ") == 3 - report.bindings, "removing an indented binding removes its line without leaving a blank one");
    fitted = Fit("indented-impossible", indented, 0, {}, report);
    Check(!report.Fits() && NoBlankLines(fitted) && Count(fitted, L"<binding ") == 1, "the smallest indented result is still tidy and well-formed");
}

static void TestNeverLargerStableAndMonotonic() {
    const std::vector<std::pair<std::string, std::wstring>> inputs{
        {"genshin", GenshinFiveRowTileXml}, {"game", GameTile(2, 3, 5, true, true)},
        {"game-delayed", GameTile(2, 3, 5, true, true, Repeat(L"Refreshed 2h ago. Refresh delayed: code -3. ", 4))},
        {"rss", RssTile(L"Plain English summary text that the tile would hide anyway. ", 8)},
        {"rss-cjk", RssTile(L"新しいニュースの要約です。", 20)},
        {"indented", IndentedTile(Repeat(L"Café &amp; \U0001f600 ", 20))}};
    std::size_t fits = 0, failures = 0;
    for (const auto& input : inputs) {
        std::size_t previous = Bytes(input.second);
        for (std::size_t step = 0;; ++step) {
            const auto over = step * 251;
            if (over > Bytes(input.second) + 251) break;
            const auto limit = Bytes(input.second) + 250 > over ? Bytes(input.second) + 250 - over : 0;
            payload::FitReport report;
            const auto fitted = Fit("sweep-" + input.first, input.second, limit, GameGaps, report);
            Check(report.after <= previous, "a smaller limit never produces a larger payload");
            previous = report.after; (report.Fits() ? fits : failures)++;
            if (!limit) break;
        }
    }
    Check(fits > 30 && failures > 3, "the sweep covers limits that fit and limits that cannot be met");
}

static void TestUnreadable() {
    const auto broken = L"<tile><visual><binding template=\"TileWide\">" + std::wstring(6000, L'x') + L"</visual></tile>";
    payload::FitReport report;
    Check(payload::FitTileXml(broken, payload::Limit5KB, GameGaps, report) == broken && !report.parsed && !report.Fits() && !report.Changed() &&
        payload::DescribeFit(report) == L"the XML could not be read, so nothing was removed",
        "an unreadable oversized payload is returned unchanged and reported");
}

static void Dump(const std::string& directory) {
    for (const auto& sample : samples) {
        std::ofstream file(directory + "/" + sample.first + ".xml", std::ios::binary);
        const auto bytes = Utf8(sample.second);
        file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        Check(static_cast<bool>(file), "fitted sample is written for the external XML parser");
    }
    std::cout << "Wrote " << samples.size() << " fitted samples to " << directory << "\n";
}

int main(int argc, char** argv) {
    try {
        TestMeasurementAndReading(); TestUnderLimit(); TestGenshinPayload(); TestStagesInOrder();
        TestEntitiesSurrogatesAndIndentation(); TestNeverLargerStableAndMonotonic(); TestUnreadable();
        if (argc == 3 && std::string(argv[1]) == "--dump") Dump(argv[2]);
        std::cout << "Tile payload limit: " << checks << " checks passed; no Windows APIs invoked\n";
        return 0;
    } catch (const std::exception& error) { std::cerr << "FAIL: " << error.what() << '\n'; return 1; }
}
