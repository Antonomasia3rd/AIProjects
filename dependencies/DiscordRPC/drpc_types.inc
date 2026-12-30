struct IpcOptions
{
    int connectTimeoutMs = 250;
    int responseTimeoutMs = 5000;
};

struct SystemStats
{
    double cpuPercent = 0.0;
    double ramPercent = 0.0;
    double totalRamGb = 0.0;
    double usedRamGb = 0.0;
    double availRamGb = 0.0;
};

struct BatteryInfo
{
    bool hasBattery = false;
    int percent = 0;
    bool plugged = false;
    bool charging = false;
    std::wstring remainingText;
    std::wstring timeToFullText;
};

struct ForegroundWindowInfo
{
    std::wstring title;
    std::wstring className;
    std::wstring exeName;
    std::wstring exePath;
    DWORD pid = 0;
};

struct TemplateContext
{
    std::map<std::wstring, std::wstring, std::less<>> tokens;
    int idleSeconds = 0;
};

struct AssetInfo
{
    std::wstring image;
    std::wstring text;
};

struct PresencePayload
{
    std::string activityJson;
    TemplateContext context;
    std::wstring button1Label;
    std::wstring button2Label;
    std::int64_t activityStartUtc = 0;
};

struct GatewayOptions
{
    std::wstring browser = L"Chrome";
    std::wstring systemLocale;
    std::wstring browserUserAgent;
    std::wstring browserVersion;
    std::wstring osVersion;
    std::wstring releaseChannel;
    int clientBuildNumber = 698700;
    int capabilities = 16381;
    int connectTimeoutMs = 10000;
    int helloTimeoutMs = 10000;
    int readyTimeoutMs = 30000;
    int sendTimeoutMs = 10000;
    int closeTimeoutMs = 2000;
    int assetFetchTimeoutMs = 10000;
    std::wstring assetFetchUserAgent;
};
