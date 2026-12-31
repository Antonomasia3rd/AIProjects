#if __has_include("DesktopStubVersionDefines.inc")
#include "DesktopStubVersionDefines.inc"
#endif
#include "ga_version.h"

std::wstring DesktopStubPackageVersion()
{
    return DESKTOPSTUB_VERSION_TEXT_W;
}

std::wstring DesktopStubReleaseTag()
{
    return DESKTOPSTUB_WIDEN(DESKTOPSTUB_RELEASE_TAG);
}

std::wstring DesktopStubVersionDisplayText()
{
    std::wstring tag = DesktopStubReleaseTag();
    std::wstring version = DesktopStubPackageVersion();
    if (tag.empty())
        return version;
    return tag + L" (" + version + L")";
}
