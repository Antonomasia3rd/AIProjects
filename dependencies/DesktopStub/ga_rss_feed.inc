// RSS/Atom data provider. Composition, rendering, refresh scheduling, and delivery
// are owned by the content host; this module never publishes notifications.

#include "../http_fetch.inc"
#include "../winrt_activation.h"

struct RssFeedItem
{
    std::wstring title;
    std::wstring summary;
    std::wstring link;
    std::wstring date;
    std::wstring identity;
};

struct RssFeedSnapshot
{
    bool ok = false;
    std::wstring sourceTitle;
    std::wstring status;
    std::vector<RssFeedItem> items;
};

struct RssFeedSettings
{
    bool valid = true;
    std::wstring validationError;
    std::wstring feedUrl;
    std::wstring userAgent = L"Mozilla/5.0 (Windows NT; DesktopStub RSS Live Tile)";
    int updateIntervalSeconds = 900;
    int maxItems = 5;
    int httpTimeoutSeconds = 20;
    size_t maxFeedBytes = 2 * 1024 * 1024;
};

// ---------------------------------------------------------------------------
// Small text helpers
// ---------------------------------------------------------------------------

static std::wstring RssCollapseWhitespace(const std::wstring& value)
{
    std::wstring out;
    out.reserve(value.size());
    bool inWhitespace = false;
    for (wchar_t ch : value)
    {
        if (iswspace(ch))
        {
            if (!out.empty())
                inWhitespace = true;
            continue;
        }
        if (inWhitespace && !out.empty())
            out.push_back(L' ');
        out.push_back(ch);
        inWhitespace = false;
    }
    return aip::Trim(out);
}

static std::wstring RssDecodeHtmlEntities(const std::wstring& value)
{
    std::wstring out;
    out.reserve(value.size());
    for (size_t i = 0; i < value.size(); ++i)
    {
        if (value[i] == L'&')
        {
            const size_t semi = value.find(L';', i + 1);
            if (semi != std::wstring::npos && semi - i <= 12)
            {
                const std::wstring entity = value.substr(i + 1, semi - i - 1);
                if (!entity.empty() && entity[0] == L'#')
                {
                    std::uint32_t cp = 0;
                    bool valid = false;
                    if (entity.size() > 2 && (entity[1] == L'x' || entity[1] == L'X'))
                    {
                        valid = true;
                        for (size_t k = 2; k < entity.size(); ++k)
                        {
                            const wchar_t c = entity[k];
                            const int d = c >= L'0' && c <= L'9' ? c - L'0' : c >= L'a' && c <= L'f' ? c - L'a' + 10 : c >= L'A' && c <= L'F' ? c - L'A' + 10 : -1;
                            if (d < 0 || cp > 0x10FFFF) { valid = false; break; }
                            cp = (cp << 4) | static_cast<std::uint32_t>(d);
                        }
                    }
                    else if (entity.size() > 1)
                    {
                        valid = true;
                        for (size_t k = 1; k < entity.size(); ++k)
                        {
                            const wchar_t c = entity[k];
                            if (c < L'0' || c > L'9' || cp > 0x10FFFF) { valid = false; break; }
                            cp = cp * 10 + static_cast<std::uint32_t>(c - L'0');
                        }
                    }
                    if (valid && cp > 0 && cp <= 0x10FFFF && (cp < 0xD800 || cp > 0xDFFF))
                    {
                        if (cp < 0x20 || cp == 0x7F) out.push_back(L' ');
                        else if (cp > 0xFFFF)
                        {
                            if constexpr (sizeof(wchar_t) == 2)
                            {
                                cp -= 0x10000;
                                out.push_back(static_cast<wchar_t>(0xD800 + (cp >> 10)));
                                out.push_back(static_cast<wchar_t>(0xDC00 + (cp & 0x3FF)));
                            }
                            else out.push_back(static_cast<wchar_t>(cp));
                        }
                        else out.push_back(static_cast<wchar_t>(cp));
                        i = semi;
                        continue;
                    }
                }
                else
                {
                    const wchar_t* replacement = nullptr;
                    if (entity == L"amp") replacement = L"&";
                    else if (entity == L"lt") replacement = L"<";
                    else if (entity == L"gt") replacement = L">";
                    else if (entity == L"quot") replacement = L"\"";
                    else if (entity == L"apos") replacement = L"'";
                    else if (entity == L"nbsp") replacement = L" ";
                    else if (entity == L"mdash") replacement = L"\u2014";
                    else if (entity == L"ndash") replacement = L"\u2013";
                    else if (entity == L"hellip") replacement = L"\u2026";
                    if (replacement)
                    {
                        out += replacement;
                        i = semi;
                        continue;
                    }
                }
            }
        }
        out.push_back(value[i]);
    }
    return out;
}

static std::wstring RssStripHtmlTags(const std::wstring& value)
{
    std::wstring out;
    out.reserve(value.size());
    const auto asciiLower = [](wchar_t c) -> wchar_t {
        return (c >= L'A' && c <= L'Z') ? static_cast<wchar_t>(c + (L'a' - L'A')) : c;
    };
    const auto findTagClose = [&](size_t start) -> size_t {
        wchar_t quote = 0;
        for (size_t pos = start; pos < value.size(); ++pos)
        {
            const wchar_t ch = value[pos];
            if (quote != 0)
            {
                if (ch == quote) quote = 0;
            }
            else if (ch == L'"' || ch == L'\'')
            {
                quote = ch;
            }
            else if (ch == L'>')
            {
                return pos;
            }
        }
        return std::wstring::npos;
    };
    const auto findClosingRawTag = [&](size_t start, const wchar_t* tagName) -> size_t {
        const size_t tagLen = wcslen(tagName);
        for (size_t pos = start; pos + tagLen + 2 < value.size(); ++pos)
        {
            if (value[pos] != L'<' || value[pos + 1] != L'/') continue;
            bool match = true;
            for (size_t k = 0; k < tagLen; ++k)
            {
                if (asciiLower(value[pos + 2 + k]) != tagName[k]) { match = false; break; }
            }
            if (!match) continue;
            size_t tail = pos + 2 + tagLen;
            while (tail < value.size() && iswspace(value[tail])) ++tail;
            if (tail < value.size() && value[tail] == L'>')
                return tail;
        }
        return std::wstring::npos;
    };
    for (size_t i = 0; i < value.size(); ++i)
    {
        if (value[i] == L'<')
        {
            if (value.compare(i, 4, L"<!--") == 0)
            {
                const size_t commentEnd = value.find(L"-->", i + 4);
                if (commentEnd != std::wstring::npos)
                {
                    out.push_back(L' ');
                    i = commentEnd + 2;
                    continue;
                }
            }
            else if (i + 1 < value.size())
            {
                const wchar_t next = value[i + 1];
                const bool looksLikeTag =
                    (next >= L'a' && next <= L'z') ||
                    (next >= L'A' && next <= L'Z') ||
                    next == L'/' || next == L'!' || next == L'?';
                if (looksLikeTag)
                {
                    const size_t close = findTagClose(i + 1);
                    if (close != std::wstring::npos)
                    {
                        std::wstring tagName;
                        for (size_t p = i + 1; p < close && ((value[p] >= L'a' && value[p] <= L'z') || (value[p] >= L'A' && value[p] <= L'Z')); ++p)
                            tagName.push_back(asciiLower(value[p]));
                        out.push_back(L' ');
                        if (tagName == L"script" || tagName == L"style")
                        {
                            const size_t rawEnd = findClosingRawTag(close + 1, tagName.c_str());
                            i = rawEnd != std::wstring::npos ? rawEnd : value.size() - 1;
                        }
                        else
                        {
                            i = close;
                        }
                        continue;
                    }
                }
            }
        }
        out.push_back(value[i]);
    }
    return RssCollapseWhitespace(RssDecodeHtmlEntities(out));
}

static std::wstring RssLimitText(std::wstring value, size_t maxChars)
{
    value = RssCollapseWhitespace(value);
    if (value.size() <= maxChars)
        return value;
    const auto trimSurrogate = [](const std::wstring& text, size_t limit) -> size_t {
        if (limit > 0 && limit < text.size() &&
            text[limit - 1] >= 0xD800 && text[limit - 1] <= 0xDBFF &&
            text[limit] >= 0xDC00 && text[limit] <= 0xDFFF)
            --limit;
        return limit;
    };
    if (maxChars <= 3)
        return value.substr(0, trimSurrogate(value, maxChars));
    value.resize(trimSurrogate(value, maxChars - 3));
    while (!value.empty() && iswspace(value.back()))
        value.pop_back();
    value += L"...";
    return value;
}

static std::wstring RssLocalXmlName(const std::wstring& name)
{
    size_t colon = name.rfind(L':');
    std::wstring local = colon == std::wstring::npos ? name : name.substr(colon + 1);
    return aip::ToLower(local);
}

static bool RssNameMatches(const std::wstring& localName, std::initializer_list<const wchar_t*> names)
{
    for (const wchar_t* name : names)
    {
        if (localName == name)
            return true;
    }
    return false;
}

// ---------------------------------------------------------------------------
// Charset-aware byte decoding
// ---------------------------------------------------------------------------

static UINT RssCharsetCodePage(const std::wstring& charset)
{
    std::wstring c = aip::ToLower(aip::Trim(charset));
    if (c.empty()) return 0;
    if (c == L"utf-8" || c == L"utf8") return CP_UTF8;
    if (c == L"us-ascii" || c == L"ascii") return 20127;
    if (c == L"iso-8859-1" || c == L"latin1") return 28591;
    if (c == L"windows-1252" || c == L"cp1252") return 1252;
    return 0;
}

static std::wstring RssExtractCharset(const std::wstring& value)
{
    std::wstring lower = aip::ToLower(value);
    size_t search = 0;
    size_t pos = std::wstring::npos;
    while ((search = lower.find(L"charset", search)) != std::wstring::npos)
    {
        size_t eq = search + 7;
        while (eq < lower.size() && iswspace(lower[eq]))
            ++eq;
        if (eq < lower.size() && lower[eq] == L'=')
        {
            pos = eq + 1;
            break;
        }
        search += 7;
    }
    if (pos == std::wstring::npos)
        return L"";
    while (pos < value.size() && iswspace(value[pos]))
        ++pos;
    if (pos >= value.size())
        return L"";
    std::wstring charset;
    if (value[pos] == L'"' || value[pos] == L'\'')
    {
        const wchar_t quote = value[pos++];
        size_t end = value.find(quote, pos);
        charset = end == std::wstring::npos ? value.substr(pos) : value.substr(pos, end - pos);
    }
    else
    {
        size_t end = pos;
        while (end < value.size() && value[end] != L';' && !iswspace(value[end]))
            ++end;
        charset = value.substr(pos, end - pos);
    }
    return aip::Trim(charset);
}

static std::wstring RssXmlDeclaredEncoding(const std::vector<BYTE>& bytes)
{
    size_t scanLen = (std::min)(bytes.size(), static_cast<size_t>(256));
    std::string head(reinterpret_cast<const char*>(bytes.data()), scanLen);
    std::string lowerHead = head;
    for (char& ch : lowerHead)
    {
        unsigned char uch = static_cast<unsigned char>(ch);
        if (uch >= 'A' && uch <= 'Z') ch = static_cast<char>(uch + ('a' - 'A'));
    }
    size_t declStart = lowerHead.find("<?xml");
    if (declStart == std::string::npos)
        return L"";
    size_t declEnd = lowerHead.find("?>", declStart);
    if (declEnd == std::string::npos)
        return L"";
    std::string decl = head.substr(declStart, declEnd - declStart);
    std::string lowerDecl = lowerHead.substr(declStart, declEnd - declStart);
    size_t encPos = lowerDecl.find("encoding");
    if (encPos == std::string::npos)
        return L"";
    size_t eqPos = encPos + 8;
    while (eqPos < lowerDecl.size() && (lowerDecl[eqPos] == ' ' || lowerDecl[eqPos] == '\t' || lowerDecl[eqPos] == '\r' || lowerDecl[eqPos] == '\n'))
        ++eqPos;
    if (eqPos >= lowerDecl.size() || lowerDecl[eqPos] != '=')
        return L"";
    size_t quoteStart = decl.find_first_of("\"'", eqPos + 1);
    if (quoteStart == std::string::npos)
        return L"";
    char quoteChar = decl[quoteStart];
    size_t quoteEnd = decl.find(quoteChar, quoteStart + 1);
    if (quoteEnd == std::string::npos)
        return L"";
    std::wstring result;
    result.reserve(quoteEnd - quoteStart - 1);
    for (size_t pos = quoteStart + 1; pos < quoteEnd; ++pos)
        result.push_back(static_cast<wchar_t>(static_cast<unsigned char>(decl[pos])));
    return result;
}

static bool RssDecodeFeedBytes(
    const std::vector<BYTE>& bytes,
    const std::wstring& contentTypeHeader,
    std::wstring& text)
{
    text.clear();
    if (bytes.empty())
        return true;

    if (bytes.size() >= 2 && ((bytes[0] == 0xFF && bytes[1] == 0xFE) || (bytes[0] == 0xFE && bytes[1] == 0xFF)))
    {
        const bool bigEndian = bytes[0] == 0xFE;
        const size_t payloadBytes = bytes.size() - 2;
        if ((payloadBytes & 1u) != 0)
            return false;
        const size_t units = payloadBytes / 2;
        text.resize(units);
        for (size_t i = 0; i < units; ++i)
        {
            const unsigned b0 = bytes[2 + i * 2];
            const unsigned b1 = bytes[2 + i * 2 + 1];
            text[i] = static_cast<wchar_t>(bigEndian ? ((b0 << 8) | b1) : ((b1 << 8) | b0));
        }
        return true;
    }

    const bool hasUtf8Bom = bytes.size() >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF;
    const BYTE* payload = bytes.data() + (hasUtf8Bom ? 3 : 0);
    const size_t payloadSize = bytes.size() - (hasUtf8Bom ? 3 : 0);
    if (hasUtf8Bom)
    {
        if (payloadSize == 0)
            return true;
        if (aip::DecodeCodePageText(CP_UTF8, payload, payloadSize, text, MB_ERR_INVALID_CHARS))
            return true;
    }

    UINT codePage = RssCharsetCodePage(RssExtractCharset(contentTypeHeader));
    if (codePage == 0)
        codePage = RssCharsetCodePage(RssXmlDeclaredEncoding(bytes));

    if (codePage != 0 && aip::DecodeCodePageText(codePage, payload, payloadSize, text, codePage == CP_UTF8 ? MB_ERR_INVALID_CHARS : 0))
        return true;
    if (aip::DecodeCodePageText(CP_UTF8, payload, payloadSize, text, MB_ERR_INVALID_CHARS))
        return true;
    return aip::DecodeCodePageText(1252, bytes.data(), bytes.size(), text, 0);
}

template<class Reader> static RssFeedSettings ReadRssFeedSettingsWith(Reader read)
{
    RssFeedSettings settings;
    std::wstring feedUrl = read(L"RssFeed", L"FeedUrl", L"");
    std::wstring userAgent = read(
        L"RssFeed",
        L"UserAgent",
        L"Mozilla/5.0 (Windows NT; DesktopStub RSS Live Tile)");
    std::wstring updateInterval = read(L"RssFeed", L"UpdateIntervalSeconds", L"900");
    std::wstring maxItems = read(L"RssFeed", L"MaxItems", L"5");
    std::wstring httpTimeout = read(L"RssFeed", L"HttpTimeoutSeconds", L"20");
    std::wstring maxFeedBytes = read(L"RssFeed", L"MaxFeedBytes", L"2097152");
    if (!ValidateDesktopStubContentProfileValues(
            L"RssFeed",
            feedUrl,
            userAgent,
            updateInterval,
            maxItems,
            httpTimeout,
            maxFeedBytes,
            settings.validationError))
    {
        settings.valid = false;
        return settings;
    }

    settings.feedUrl = aip::Trim(feedUrl);
    settings.userAgent = aip::Trim(userAgent);
    aip::ParseIntValue(updateInterval, settings.updateIntervalSeconds);
    aip::ParseIntValue(maxItems, settings.maxItems);
    aip::ParseIntValue(httpTimeout, settings.httpTimeoutSeconds);
    int parsedMaxFeedBytes = 2 * 1024 * 1024;
    aip::ParseIntValue(maxFeedBytes, parsedMaxFeedBytes);
    settings.maxFeedBytes = static_cast<size_t>(parsedMaxFeedBytes);
    return settings;
}
static RssFeedSettings ReadRssFeedSettings() { return ReadRssFeedSettingsWith(IniReadS); }

// ---------------------------------------------------------------------------
// WinHTTP fetch
// ---------------------------------------------------------------------------

static bool RssHttpGetText(
    const RssFeedSettings& settings,
    std::wstring& text,
    std::wstring& error,
    const std::function<bool()>& canceled = {})
{
    text.clear();
    error.clear();
    std::wstring normalizedUrl;
    if (!ValidateRssFeedUrlSetting(settings.feedUrl, false, normalizedUrl, error))
        return false;

    aip::HttpFetchOptions options;
    options.url = normalizedUrl;
    options.userAgent = settings.userAgent;
    options.accept = L"application/rss+xml, application/atom+xml, application/xml, text/xml, */*";
    options.timeout = std::chrono::milliseconds(static_cast<long long>(settings.httpTimeoutSeconds) * 1000);
    options.maximumBytes = settings.maxFeedBytes;
    options.canceled = [canceled] { return !g_running.load() || (canceled && canceled()); };
    aip::HttpFetchResponse response;
    if (!aip::FetchHttpBytes(options, response, error))
        return false;
    if (!RssDecodeFeedBytes(response.body, response.contentType, text))
    {
        error = L"Feed response could not be decoded as text.";
        return false;
    }
    return true;
}
// ---------------------------------------------------------------------------
// WinRT XML DOM parsing
// ---------------------------------------------------------------------------

static std::wstring RssChildText(
    const winrt::Windows::Data::Xml::Dom::IXmlNode& node,
    std::initializer_list<const wchar_t*> names)
{
    auto children = node.ChildNodes();
    for (uint32_t i = 0; i < children.Length(); ++i)
    {
        auto child = children.Item(i);
        std::wstring local = RssLocalXmlName(child.NodeName().c_str());
        if (RssNameMatches(local, names))
        {
            std::wstring text = RssCollapseWhitespace(child.InnerText().c_str());
            if (!text.empty())
                return text;
        }
    }
    return L"";
}

static std::wstring RssChildHtmlText(
    const winrt::Windows::Data::Xml::Dom::IXmlNode& node,
    std::initializer_list<const wchar_t*> names)
{
    return RssStripHtmlTags(RssChildText(node, names));
}

static std::wstring RssChildTitleText(const winrt::Windows::Data::Xml::Dom::IXmlNode& node)
{
    auto children = node.ChildNodes();
    for (uint32_t i = 0; i < children.Length(); ++i)
    {
        auto child = children.Item(i);
        std::wstring local = RssLocalXmlName(child.NodeName().c_str());
        if (local == L"title")
        {
            std::wstring text = RssCollapseWhitespace(child.InnerText().c_str());
            if (text.empty())
                continue;
            auto element = child.try_as<winrt::Windows::Data::Xml::Dom::IXmlElement>();
            if (element)
            {
                std::wstring type = aip::ToLower(aip::Trim(element.GetAttribute(L"type").c_str()));
                if (type == L"html")
                    return RssStripHtmlTags(text);
            }
            return text;
        }
    }
    return L"";
}

static std::wstring RssChildLink(const winrt::Windows::Data::Xml::Dom::IXmlNode& node)
{
    auto children = node.ChildNodes();
    std::wstring plainLink;
    for (uint32_t i = 0; i < children.Length(); ++i)
    {
        auto child = children.Item(i);
        std::wstring local = RssLocalXmlName(child.NodeName().c_str());
        if (local == L"link")
        {
            auto element = child.try_as<winrt::Windows::Data::Xml::Dom::IXmlElement>();
            if (element)
            {
                std::wstring href = element.GetAttribute(L"href").c_str();
                std::wstring rel = aip::ToLower(aip::Trim(element.GetAttribute(L"rel").c_str()));
                if (!href.empty() && (rel.empty() || rel == L"alternate"))
                    return aip::Trim(href);
            }
            std::wstring text = RssCollapseWhitespace(child.InnerText().c_str());
            if (!text.empty() && plainLink.empty())
                plainLink = text;
        }
    }
    return plainLink;
}

static std::vector<winrt::Windows::Data::Xml::Dom::IXmlNode> RssFindDescendantsByLocalName(
    const winrt::Windows::Data::Xml::Dom::IXmlNode& root,
    std::initializer_list<const wchar_t*> names,
    size_t maxResults)
{
    std::vector<winrt::Windows::Data::Xml::Dom::IXmlNode> matches;
    if (root == nullptr)
        return matches;

    std::vector<winrt::Windows::Data::Xml::Dom::IXmlNode> pending;
    pending.push_back(root);
    for (size_t index = 0; index < pending.size() && (maxResults == 0 || matches.size() < maxResults); ++index)
    {
        auto node = pending[index];

        auto children = node.ChildNodes();
        for (uint32_t i = 0; i < children.Length(); ++i)
        {
            auto child = children.Item(i);
            std::wstring local = RssLocalXmlName(child.NodeName().c_str());
            if (RssNameMatches(local, names))
            {
                matches.push_back(child);
                if (maxResults != 0 && matches.size() >= maxResults)
                    break;
            }
            else
            {
                pending.push_back(child);
            }
        }
    }
    return matches;
}

static RssFeedSnapshot RssParseFeedXml(const std::wstring& xml, const RssFeedSettings& settings)
{
    RssFeedSnapshot snapshot;

    try
    {
        WinrtApartmentGuard apartment(winrt::apartment_type::multi_threaded);
        using namespace winrt::Windows::Data::Xml::Dom;

        const auto xmlFactory = aip::AcquireUncachedActivationFactory<XmlDocument, winrt::Windows::Foundation::IActivationFactory>();
        auto doc = xmlFactory.ActivateInstance<XmlDocument>();
        const auto loadSettingsFactory = aip::AcquireUncachedActivationFactory<XmlLoadSettings, winrt::Windows::Foundation::IActivationFactory>();
        auto loadSettings = loadSettingsFactory.ActivateInstance<XmlLoadSettings>();
        loadSettings.ProhibitDtd(true);
        loadSettings.ResolveExternals(false);
        loadSettings.ElementContentWhiteSpace(false);
        loadSettings.MaxElementDepth(64);
        doc.LoadXml(winrt::hstring(xml), loadSettings);

        auto root = doc.DocumentElement();
        auto channels = RssFindDescendantsByLocalName(root, { L"channel" }, 1);
        if (!channels.empty())
            snapshot.sourceTitle = RssChildText(channels.front(), { L"title" });
        if (snapshot.sourceTitle.empty() && root != nullptr)
            snapshot.sourceTitle = RssChildText(root, { L"title" });
        if (snapshot.sourceTitle.empty())
            snapshot.sourceTitle = L"RSS";

        auto items = RssFindDescendantsByLocalName(
            root,
            { L"item", L"entry" },
            static_cast<size_t>(settings.maxItems));
        for (const auto& node : items)
        {
            RssFeedItem item;
            item.title = RssLimitText(RssChildTitleText(node), 180);
            item.summary = RssLimitText(RssChildHtmlText(node, { L"description", L"summary", L"content" }), 240);
            item.date = RssLimitText(RssChildText(node, { L"pubdate", L"published", L"updated", L"date" }), 80);
            item.link = RssChildLink(node);
            item.identity = RssLimitText(RssChildText(node, { L"guid", L"id" }), 2048);

            if (item.title.empty())
                item.title = item.summary.empty() ? L"(untitled)" : RssLimitText(item.summary, 120);
            if (item.summary.empty())
                item.summary = item.date.empty() ? snapshot.sourceTitle : item.date;
            snapshot.items.push_back(std::move(item));
        }

        if (snapshot.items.empty())
        {
            snapshot.status = L"No RSS or Atom entries were found.";
            return snapshot;
        }

        snapshot.ok = true;
        snapshot.status = L"Loaded " + std::to_wstring(snapshot.items.size()) + L" item(s) from " + snapshot.sourceTitle + L".";
        return snapshot;
    }
    catch (const winrt::hresult_error& ex)
    {
        snapshot.status = FormatWide(L"Feed XML parse failed: 0x%08X %s", static_cast<unsigned int>(ex.code().value), ex.message().c_str());
        return snapshot;
    }
    catch (...)
    {
        snapshot.status = L"Feed XML parse failed with an unknown exception.";
        return snapshot;
    }
}

static RssFeedSnapshot ReadRssFeedSnapshot(const RssFeedSettings& settings, const std::function<bool()>& canceled = {})
{
    std::wstring xml;
    std::wstring error;
    if (!RssHttpGetText(settings, xml, error, canceled))
    {
        RssFeedSnapshot snapshot;
        snapshot.status = error;
        return snapshot;
    }
    return RssParseFeedXml(xml, settings);
}
