#pragma once

// -----------------------------------------------------------------------------
// Build/version metadata (shared across DesktopStub runtime and manifest)
// -----------------------------------------------------------------------------
#include <string>

#ifndef DESKTOPSTUB_VERSION_MAJOR
#define DESKTOPSTUB_VERSION_MAJOR 1
#endif

#ifndef DESKTOPSTUB_VERSION_MINOR
#define DESKTOPSTUB_VERSION_MINOR 0
#endif

#ifndef DESKTOPSTUB_VERSION_BUILD
#define DESKTOPSTUB_VERSION_BUILD 0
#endif

#ifndef DESKTOPSTUB_VERSION_REVISION
#define DESKTOPSTUB_VERSION_REVISION 0
#endif

#ifndef DESKTOPSTUB_RELEASE_TAG
#define DESKTOPSTUB_RELEASE_TAG "DesktopStub-v1"
#endif

#define DESKTOPSTUB_STRINGIZE2(x) #x
#define DESKTOPSTUB_STRINGIZE(x) DESKTOPSTUB_STRINGIZE2(x)
#define DESKTOPSTUB_WIDEN2(x) L##x
#define DESKTOPSTUB_WIDEN(x) DESKTOPSTUB_WIDEN2(x)

#define DESKTOPSTUB_VERSION_TEXT_W \
    DESKTOPSTUB_WIDEN(DESKTOPSTUB_STRINGIZE(DESKTOPSTUB_VERSION_MAJOR)) L"." \
    DESKTOPSTUB_WIDEN(DESKTOPSTUB_STRINGIZE(DESKTOPSTUB_VERSION_MINOR)) L"." \
    DESKTOPSTUB_WIDEN(DESKTOPSTUB_STRINGIZE(DESKTOPSTUB_VERSION_BUILD)) L"." \
    DESKTOPSTUB_WIDEN(DESKTOPSTUB_STRINGIZE(DESKTOPSTUB_VERSION_REVISION))

std::wstring DesktopStubPackageVersion();
std::wstring DesktopStubReleaseTag();
std::wstring DesktopStubVersionDisplayText();
