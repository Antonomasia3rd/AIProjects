// ==WindhawkMod==
// @id              dwm-3d-experiment
// @name            DWM 3D Transforms
// @description     Restores Windows Vista-7-8.1 3D animations using DWM internal visuals
// @version         0.3.1
// @author          xalejandro (forked by Antonomasia3rd)
// @github          https://github.com/tetawaves
// @include         dwm.exe
// @architecture    x86-64
// @compilerOptions -ld2d1 -lntdll
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# DWM 3D Transforms
Restores Windows Vista-7-8.1 3D animations using DWM internal visuals.

Keep in mind that this mod doesn't fix any of the quirks that the DWM animation system has.
Before reporting an issue make sure this is not the case.

## Supported Windows versions
- Windows 10 2004-22H2
- Windows 11 21H2-25H2

## References
- [OpenGlass](https://github.com/ALTaleX531/OpenGlass)
- 3D Aero Transforms Windhawk mod from [kieldbg](https://github.com/kieldbg)
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- windows81: false
  $name: Windows 8.1 Minimize/Restore Animation
- scaleshrink: true
  $name: Windows 7 Scale Shrink
- diagnostics:
  - fileLogging: false
    $name: Enable file logging
    $description: Opt-in file logging for headless diagnostics (e.g. via tools/CollectWindhawkLogs.ps1).
  - fileLogPath: ""
    $name: File log path
    $description: Target .log file path (supports environment variables like %USERPROFILE%).
  $name: Diagnostics
*/
// ==/WindhawkModSettings==

// @include-dep "dependencies/WindhawkCommon/wh_hook_drain.h"
// @include-dep "dependencies/WindhawkCommon/wh_file_log.h"

static wh_common::FileLogger g_fileLogger;

static void LoadFileLoggerSettings() {
    wh_common::LoadWindhawkFileLoggerSettings(g_fileLogger);
}

#define ModLog(...)                                                    \
    do {                                                               \
        Wh_Log(__VA_ARGS__);                                           \
        if (g_fileLogger.IsEnabled()) {                                \
            g_fileLogger.Logf(__LINE__, __func__, __VA_ARGS__);        \
        }                                                              \
    } while (0)

#include <windhawk_utils.h>
#include <d2d1_1.h>
#include <d3d9types.h>
#include <uxtheme.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>
#include <unordered_map>

EXTERN_C NTSYSAPI NTSTATUS NTAPI RtlGetVersion(PRTL_OSVERSIONINFOW lpVersionInformation);

// Bring D2D1 stuff that is not included in MinGW headers
#ifdef __cplusplus
extern "C"
{
#endif

    void WINAPI
    D2D1SinCos(
      _In_ FLOAT angle,
      _Out_ FLOAT *s,
      _Out_ FLOAT *c
      );
           
    FLOAT WINAPI
    D2D1Tan(
        _In_ FLOAT angle
        );
        
    FLOAT WINAPI
    D2D1Vec3Length(
      _In_ FLOAT x,
      _In_ FLOAT y,
      _In_ FLOAT z
      );
        
#ifdef __cplusplus
}
#endif

namespace D2D1
{
    class Matrix4x4F : public D2D1_MATRIX_4X4_F
    {
    public:

        COM_DECLSPEC_NOTHROW
        inline
        Matrix4x4F(
            FLOAT m11, FLOAT m12, FLOAT m13, FLOAT m14,
            FLOAT m21, FLOAT m22, FLOAT m23, FLOAT m24,
            FLOAT m31, FLOAT m32, FLOAT m33, FLOAT m34,
            FLOAT m41, FLOAT m42, FLOAT m43, FLOAT m44
            )
        {
            _11 = m11;
            _12 = m12;
            _13 = m13;
            _14 = m14;

            _21 = m21;
            _22 = m22;
            _23 = m23;
            _24 = m24;

            _31 = m31;
            _32 = m32;
            _33 = m33;
            _34 = m34;

            _41 = m41;
            _42 = m42;
            _43 = m43;
            _44 = m44;
        }

        COM_DECLSPEC_NOTHROW
        inline
        Matrix4x4F()
        {
            _11 = 1;
            _12 = 0;
            _13 = 0;
            _14 = 0;

            _21 = 0;
            _22 = 1;
            _23 = 0;
            _24 = 0;

            _31 = 0;
            _32 = 0;
            _33 = 1;
            _34 = 0;

            _41 = 0;
            _42 = 0;
            _43 = 0;
            _44 = 1;
        }

        COM_DECLSPEC_NOTHROW
        inline
        bool
        operator==(
            const Matrix4x4F& r
            ) const
        {
            return _11 == r._11 && _12 == r._12 && _13 == r._13 && _14 == r._14 &&
                   _21 == r._21 && _22 == r._22 && _23 == r._23 && _24 == r._24 &&
                   _31 == r._31 && _32 == r._32 && _33 == r._33 && _34 == r._34 &&
                   _41 == r._41 && _42 == r._42 && _43 == r._43 && _44 == r._44;
        }

        COM_DECLSPEC_NOTHROW
        inline
        bool
        operator!=(
            const Matrix4x4F& r
            ) const
        {
            return !(*this == r);
        }

        static
        COM_DECLSPEC_NOTHROW
        inline
        Matrix4x4F
        Translation(FLOAT x, FLOAT y, FLOAT z)
        {
            Matrix4x4F translation;

            translation._11 = 1.0; translation._12 = 0.0; translation._13 = 0.0; translation._14 = 0.0;
            translation._21 = 0.0; translation._22 = 1.0; translation._23 = 0.0; translation._24 = 0.0;
            translation._31 = 0.0; translation._32 = 0.0; translation._33 = 1.0; translation._34 = 0.0;
            translation._41 = x;   translation._42 = y;   translation._43 = z;   translation._44 = 1.0;

            return translation;
        }

        static
        COM_DECLSPEC_NOTHROW
        inline
        Matrix4x4F
        Scale(FLOAT x, FLOAT y, FLOAT z)
        {
            Matrix4x4F scale;

            scale._11 = x;   scale._12 = 0.0; scale._13 = 0.0; scale._14 = 0.0;
            scale._21 = 0.0; scale._22 = y;   scale._23 = 0.0; scale._24 = 0.0;
            scale._31 = 0.0; scale._32 = 0.0; scale._33 = z;   scale._34 = 0.0;
            scale._41 = 0.0; scale._42 = 0.0; scale._43 = 0.0; scale._44 = 1.0;

            return scale;
        }

        static
        COM_DECLSPEC_NOTHROW
        inline
        Matrix4x4F
        RotationX(FLOAT degreeX)
        {
            FLOAT angleInRadian = degreeX * (3.141592654f / 180.0f);

            FLOAT sinAngle = 0.0;
            FLOAT cosAngle = 0.0;
            D2D1SinCos(angleInRadian, &sinAngle, &cosAngle);

            Matrix4x4F rotationX(
                1, 0,         0,        0,
                0, cosAngle,  sinAngle, 0,
                0, -sinAngle, cosAngle, 0,
                0, 0,         0,        1
                );

            return rotationX;
        }

        static
        COM_DECLSPEC_NOTHROW
        inline
        Matrix4x4F
        RotationY(FLOAT degreeY)
        {
            FLOAT angleInRadian = degreeY * (3.141592654f / 180.0f);

            FLOAT sinAngle = 0.0;
            FLOAT cosAngle = 0.0;
            D2D1SinCos(angleInRadian, &sinAngle, &cosAngle);

            Matrix4x4F rotationY(
                cosAngle, 0, -sinAngle, 0,
                0,        1, 0,         0,
                sinAngle, 0, cosAngle,  0,
                0,        0, 0,         1
                );

            return rotationY;
        }

        static
        COM_DECLSPEC_NOTHROW
        inline
        Matrix4x4F
        RotationZ(FLOAT degreeZ)
        {
            FLOAT angleInRadian = degreeZ * (3.141592654f / 180.0f);

            FLOAT sinAngle = 0.0;
            FLOAT cosAngle = 0.0;
            D2D1SinCos(angleInRadian, &sinAngle, &cosAngle);

            Matrix4x4F rotationZ(
                cosAngle,  sinAngle, 0, 0,
                -sinAngle, cosAngle, 0, 0,
                0,         0,        1, 0,
                0,         0,        0, 1
                );

            return rotationZ;
        }

        //
        // 3D Rotation matrix for an arbitrary axis specified by x, y and z
        //
        static
        COM_DECLSPEC_NOTHROW
        inline
        Matrix4x4F
        RotationArbitraryAxis(FLOAT x, FLOAT y, FLOAT z, FLOAT degree)
        {
            // Normalize the vector represented by x, y, and z
            FLOAT magnitude = D2D1Vec3Length(x, y, z);
            if (magnitude == 0.0f)
            {
                return Matrix4x4F(
                    1, 0, 0, 0,
                    0, 1, 0, 0,
                    0, 0, 1, 0,
                    0, 0, 0, 1
                    );
            }
            x /= magnitude;
            y /= magnitude;
            z /= magnitude;

            FLOAT angleInRadian = degree * (3.141592654f / 180.0f);

            FLOAT sinAngle = 0.0;
            FLOAT cosAngle = 0.0;
            D2D1SinCos(angleInRadian, &sinAngle, &cosAngle);

            FLOAT oneMinusCosAngle = 1 - cosAngle;

            Matrix4x4F rotationArb(
                1             + oneMinusCosAngle * (x * x - 1),
                z  * sinAngle + oneMinusCosAngle *  x * y,
                -y * sinAngle + oneMinusCosAngle *  x * z,
                0,

                -z * sinAngle + oneMinusCosAngle *  y * x,
                1             + oneMinusCosAngle * (y * y - 1),
                x  * sinAngle + oneMinusCosAngle *  y * z,
                0,

                y  * sinAngle + oneMinusCosAngle *  z * x,
                -x * sinAngle + oneMinusCosAngle *  z * y,
                1             + oneMinusCosAngle * (z * z - 1) ,
                0,

                0, 0, 0, 1
                );

            return rotationArb;
        }

        static
        COM_DECLSPEC_NOTHROW
        inline
        Matrix4x4F
        SkewX(FLOAT degreeX)
        {
            FLOAT angleInRadian = degreeX * (3.141592654f / 180.0f);

            FLOAT tanAngle = D2D1Tan(angleInRadian);

            Matrix4x4F skewX(
                1,          0,  0, 0,
                tanAngle,   1,  0, 0,
                0,          0,  1, 0,
                0,          0,  0, 1
                );

            return skewX;
        }

        static
        COM_DECLSPEC_NOTHROW
        inline
        Matrix4x4F
        SkewY(FLOAT degreeY)
        {
            FLOAT angleInRadian = degreeY * (3.141592654f / 180.0f);

            FLOAT tanAngle = D2D1Tan(angleInRadian);

            Matrix4x4F skewY(
                1,  tanAngle,   0, 0,
                0,  1,          0, 0,
                0,  0,          1, 0,
                0,  0,          0, 1
                );

            return skewY;
        }


        static
        COM_DECLSPEC_NOTHROW
        inline
        Matrix4x4F
        PerspectiveProjection(FLOAT depth)
        {
            float proj = 0;

            if (depth > 0)
            {
                proj = -1/depth;
            }

            Matrix4x4F projection(
                1, 0, 0, 0,
                0, 1, 0, 0,
                0, 0, 1, proj,
                0, 0, 0, 1
                );

            return projection;
        }

        //
        // Functions for convertion from the base D2D1_MATRIX_4X4_f to
        // this type without making a copy
        //
        static
        COM_DECLSPEC_NOTHROW
        inline
        const Matrix4x4F*
        ReinterpretBaseType(const D2D1_MATRIX_4X4_F *pMatrix)
        {
            return static_cast<const Matrix4x4F *>(pMatrix);
        }

        static
        COM_DECLSPEC_NOTHROW
        inline
        Matrix4x4F*
        ReinterpretBaseType(D2D1_MATRIX_4X4_F *pMatrix)
        {
            return static_cast<Matrix4x4F *>(pMatrix);
        }

        COM_DECLSPEC_NOTHROW
        inline
        FLOAT
        Determinant() const
        {
            FLOAT minor1 = _41 * (_12 * (_23 * _34 - _33 * _24) - _13 * (_22 * _34 - _24 * _32) + _14 * (_22 * _33 - _23 * _32));
            FLOAT minor2 = _42 * (_11 * (_23 * _34 - _33 * _24) - _13 * (_21 * _34 - _24 * _31) + _14 * (_21 * _33 - _23 * _31));
            FLOAT minor3 = _43 * (_11 * (_22 * _34 - _32 * _24) - _12 * (_21 * _34 - _24 * _31) + _14 * (_21 * _32 - _22 * _31));
            FLOAT minor4 = _44 * (_11 * (_22 * _33 - _32 * _23) - _12 * (_21 * _33 - _23 * _31) + _13 * (_21 * _32 - _22 * _31));

            return minor1 - minor2 + minor3 - minor4;
        }

        COM_DECLSPEC_NOTHROW
        inline
        bool
        IsIdentity() const
        {
            return _11 == 1.f && _12 == 0.f && _13 == 0.f && _14 == 0.f
                && _21 == 0.f && _22 == 1.f && _23 == 0.f && _24 == 0.f
                && _31 == 0.f && _32 == 0.f && _33 == 1.f && _34 == 0.f
                && _41 == 0.f && _42 == 0.f && _43 == 0.f && _44 == 1.f;
        }

        COM_DECLSPEC_NOTHROW
        inline
        void
        SetProduct(const Matrix4x4F &a, const Matrix4x4F &b)
        {
            _11 = a._11 * b._11 + a._12 * b._21 + a._13 * b._31 + a._14 * b._41;
            _12 = a._11 * b._12 + a._12 * b._22 + a._13 * b._32 + a._14 * b._42;
            _13 = a._11 * b._13 + a._12 * b._23 + a._13 * b._33 + a._14 * b._43;
            _14 = a._11 * b._14 + a._12 * b._24 + a._13 * b._34 + a._14 * b._44;

            _21 = a._21 * b._11 + a._22 * b._21 + a._23 * b._31 + a._24 * b._41;
            _22 = a._21 * b._12 + a._22 * b._22 + a._23 * b._32 + a._24 * b._42;
            _23 = a._21 * b._13 + a._22 * b._23 + a._23 * b._33 + a._24 * b._43;
            _24 = a._21 * b._14 + a._22 * b._24 + a._23 * b._34 + a._24 * b._44;
 
            _31 = a._31 * b._11 + a._32 * b._21 + a._33 * b._31 + a._34 * b._41;
            _32 = a._31 * b._12 + a._32 * b._22 + a._33 * b._32 + a._34 * b._42;
            _33 = a._31 * b._13 + a._32 * b._23 + a._33 * b._33 + a._34 * b._43;
            _34 = a._31 * b._14 + a._32 * b._24 + a._33 * b._34 + a._34 * b._44;

            _41 = a._41 * b._11 + a._42 * b._21 + a._43 * b._31 + a._44 * b._41;
            _42 = a._41 * b._12 + a._42 * b._22 + a._43 * b._32 + a._44 * b._42;
            _43 = a._41 * b._13 + a._42 * b._23 + a._43 * b._33 + a._44 * b._43;
            _44 = a._41 * b._14 + a._42 * b._24 + a._43 * b._34 + a._44 * b._44;
        }

        COM_DECLSPEC_NOTHROW
        inline
        Matrix4x4F
        operator*(const Matrix4x4F &matrix) const
        {
            Matrix4x4F result;

            result.SetProduct(*this, matrix);

            return result;
        }
    };
}

enum class WindowAnimationType
{
    AnimationNone = 0,
    AnimationOpen = 1,
    AnimationMaximize = 2,
    AnimationMinimize = 3,
    AnimationRestoreFromMaximized = 4,
    AnimationRestoreFromMinimized = 5,
    AnimationClose = 6,
};

enum os_build : ULONG
{
    build_w10_1507 = 10240,
    build_w10_1511 = 10586,
    build_w10_1607 = 14393,
    build_w10_1703 = 15063,
    build_w10_1709 = 16299,
    build_w10_1803 = 17134,
    build_w10_1809 = 17763,
    build_w10_1903 = 18362,
    build_w10_1909 = 18363,
    build_w10_2004 = 19041,
    build_w10_20h2 = 19042,
    build_w10_21h1 = 19043,
    build_w10_21h2 = 19044,
    build_w10_22h2 = 19045,
    build_w11_21h2 = 22000,
    build_w11_22h2 = 22621,
    build_w11_23h2 = 22631,
    build_w11_24h2 = 26100,
    build_w11_25h2 = 26200,
};

ULONG g_buildNumber = 0;
std::atomic<bool> g_fWindows81{false};
std::atomic<bool> g_fScaleShrink{false};
wh_common::HookDrainState g_hookDrain;
std::atomic<bool> g_pendingCompositorCleanup{false};
std::atomic<bool> g_compositorCleanupDone{true};

static bool IsReadableMemory(const void* ptr, size_t size)
{
    if (!ptr || size == 0)
    {
        return false;
    }
    const uintptr_t addr = reinterpret_cast<uintptr_t>(ptr);
    if (addr < 0x10000)
    {
        return false;
    }
    MEMORY_BASIC_INFORMATION mbi{};
    if (VirtualQuery(ptr, &mbi, sizeof(mbi)) != sizeof(mbi))
    {
        return false;
    }
    if (mbi.State != MEM_COMMIT)
    {
        return false;
    }
    const DWORD protect = mbi.Protect & 0xFF;
    const bool readable =
        protect == PAGE_READONLY ||
        protect == PAGE_READWRITE ||
        protect == PAGE_WRITECOPY ||
        protect == PAGE_EXECUTE_READ ||
        protect == PAGE_EXECUTE_READWRITE ||
        protect == PAGE_EXECUTE_WRITECOPY;
    if (!readable || (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)))
    {
        return false;
    }
    const uintptr_t regionEnd = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
    return addr <= regionEnd && (regionEnd - addr) >= size;
}

static bool IsWritableMemory(const void* ptr, size_t size)
{
    if (!ptr || size == 0)
    {
        return false;
    }
    const uintptr_t addr = reinterpret_cast<uintptr_t>(ptr);
    if (addr < 0x10000)
    {
        return false;
    }
    MEMORY_BASIC_INFORMATION mbi{};
    if (VirtualQuery(ptr, &mbi, sizeof(mbi)) != sizeof(mbi))
    {
        return false;
    }
    if (mbi.State != MEM_COMMIT)
    {
        return false;
    }
    const DWORD protect = mbi.Protect & 0xFF;
    const bool writable =
        protect == PAGE_READWRITE ||
        protect == PAGE_WRITECOPY ||
        protect == PAGE_EXECUTE_READWRITE ||
        protect == PAGE_EXECUTE_WRITECOPY;
    if (!writable || (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)))
    {
        return false;
    }
    const uintptr_t regionEnd = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
    return addr <= regionEnd && (regionEnd - addr) >= size;
}

struct CBaseObject
{
    static constexpr LONG kMaxSaneRefCount = 0x100000;
    size_t AddRef()
    {
        auto* self = reinterpret_cast<BYTE*>(this);
        if (!self || !IsWritableMemory(self, sizeof(void*) + sizeof(LONG)))
        {
            return 0;
        }
        auto* refPtr = reinterpret_cast<volatile LONG*>(self + sizeof(void*));
        for (;;)
        {
            const LONG cur = InterlockedCompareExchange(refPtr, 0, 0);
            if (cur <= 0 || cur >= kMaxSaneRefCount)
            {
                return 0;
            }
            if (InterlockedCompareExchange(refPtr, cur + 1, cur) == cur)
            {
                return static_cast<size_t>(cur + 1);
            }
        }
    }
    size_t Release()
    {
        auto* self = reinterpret_cast<BYTE*>(this);
        if (!self || !IsWritableMemory(self, sizeof(void*) + sizeof(LONG)))
        {
            return 0;
        }
        auto* refPtr = reinterpret_cast<volatile LONG*>(self + sizeof(void*));
        LONG result = -1;
        for (;;)
        {
            const LONG cur = InterlockedCompareExchange(refPtr, 0, 0);
            if (cur <= 0 || cur > kMaxSaneRefCount)
            {
                return 0;
            }
            if (InterlockedCompareExchange(refPtr, cur - 1, cur) == cur)
            {
                result = cur - 1;
                break;
            }
        }
        if (result == 0)
        {
            using ScalarDeletingDtor = void(__fastcall*)(void*, unsigned int);
            auto* vtbl = *reinterpret_cast<ScalarDeletingDtor* const*>(self);
            if (IsReadableMemory(vtbl, sizeof(ScalarDeletingDtor)) && vtbl[0])
            {
                vtbl[0](this, 1);
            }
        }
        return result > 0 ? static_cast<size_t>(result) : 0;
    }
    HRESULT QueryInterface(
        [[maybe_unused]] REFIID riid, 
        [[maybe_unused]] PVOID* ppvObject
    )
    {
        return E_NOTIMPL;
    }
    protected: virtual ~CBaseObject() {}
};

struct CMatrixTransform3dProxy : CBaseObject{};
struct CEffectGroupProxy : CBaseObject{};
struct CVisualProxy;

struct CVisual
{
    CVisualProxy *GetVisualProxy() const
    {
        if (!IsReadableMemory(this, 3 * sizeof(void*)))
        {
            return nullptr;
        }
        return reinterpret_cast<CVisualProxy* const*>(this)[2];
    }
};
struct CTimeline
{
    double *GetDurationValue()
    {
        auto* field = reinterpret_cast<double*>(this) + 3;
        return IsWritableMemory(field, sizeof(double)) ? field : nullptr;
    }
    double GetBeginValue() const
    {
        const auto* field = reinterpret_cast<const double*>(this) + 4;
        return IsReadableMemory(field, sizeof(double)) ? *field : 0.0;
    }
    double GetEndValue() const
    {
        const auto* field = reinterpret_cast<const double*>(this) + 5;
        return IsReadableMemory(field, sizeof(double)) ? *field : 0.0;
    }
    double GetCurrentValue() const
    {
        const auto* field = reinterpret_cast<const double*>(this) + 6;
        return IsReadableMemory(field, sizeof(double)) ? *field : 0.0;
    }
};
struct CWindowData
{
    const RECT *GetWindowRect() const
    {
        const auto* rect = reinterpret_cast<const RECT *>(reinterpret_cast<const BYTE *>(this) + 48);
        return IsReadableMemory(rect, sizeof(RECT)) ? rect : nullptr;
    }
};
struct CTopLevelWindow3D : CVisual
{
    WindowAnimationType GetCurrentAnimationType() const
    {
        size_t index = 84;
        if (g_buildNumber < os_build::build_w11_21h2)
        {
            index = 92;
        }
        else if (g_buildNumber < os_build::build_w11_24h2)
        {
            index = 96;
        }
        const auto* field = reinterpret_cast<WindowAnimationType const*>(this) + index;
        return IsReadableMemory(field, sizeof(WindowAnimationType))
            ? *field
            : WindowAnimationType::AnimationNone;
    }
    CWindowData *GetData() const
    {
        size_t index = 36;
        if (g_buildNumber < os_build::build_w11_21h2)
        {
            index = 41;
        }
        else if (g_buildNumber < os_build::build_w11_24h2)
        {
            index = 42;
        }
        const auto* field = reinterpret_cast<CWindowData* const*>(this) + index;
        return IsReadableMemory(field, sizeof(CWindowData*)) ? *field : nullptr;
    }
    const RECT *GetMinimizeRect() const
    {
        size_t offset = 256;
        if (g_buildNumber < os_build::build_w11_21h2)
        {
            offset = 292;
        }
        else if (g_buildNumber < os_build::build_w11_22h2)
        {
            offset = 300;
        }
        else if (g_buildNumber < os_build::build_w11_24h2)
        {
            offset = 304;
        }
        const auto* minimizeRect = reinterpret_cast<const RECT *>(reinterpret_cast<const BYTE *>(this) + offset);
        return IsReadableMemory(minimizeRect, sizeof(RECT)) ? minimizeRect : nullptr;
    }
    CTimeline* GetAnimationTimeline() const
    {
        size_t index = 40;
        if (g_buildNumber < os_build::build_w11_21h2)
        {
            index = 45;
        }
        else if (g_buildNumber < os_build::build_w11_24h2)
        {
            index = 46;
        }
        const auto* field = reinterpret_cast<CTimeline* const*>(this) + index;
        return IsReadableMemory(field, sizeof(CTimeline*)) ? *field : nullptr;
    }
};
struct CAnimatedTransitionVisual
{
    CVisual *GetVisual()
    {
        auto* visual = reinterpret_cast<CVisual *>(reinterpret_cast<BYTE *>(this) + 8);
        return IsReadableMemory(visual, sizeof(void*)) ? visual : nullptr;
    }
    int GetStoryboardId() const
    {
        size_t index = 172;
        if (g_buildNumber < os_build::build_w11_21h2)
        {
            index = 182;
        }
        else if (g_buildNumber < os_build::build_w11_24h2)
        {
            index = 184;
        }
        const auto* field = reinterpret_cast<int const*>(this) + index;
        return IsReadableMemory(field, sizeof(int)) ? *field : 0;
    }
    const RECT *GetBeginRect() const
    {
        size_t offset = 808;
        if (g_buildNumber < os_build::build_w11_21h2)
        {
            offset = 848;
        }
        else if (g_buildNumber < os_build::build_w11_24h2)
        {
            offset = 856;
        }
        const auto* beginRect = reinterpret_cast<const RECT *>(reinterpret_cast<const BYTE *>(this) + offset);
        return IsReadableMemory(beginRect, sizeof(RECT)) ? beginRect : nullptr;
    }
};
struct CDesktopManager
{
    inline static CDesktopManager** s_pDesktopManagerInstance{ nullptr };

    static CDesktopManager* GetInstance()
    {
        return (s_pDesktopManagerInstance && IsReadableMemory(s_pDesktopManagerInstance, sizeof(CDesktopManager*)))
            ? *s_pDesktopManagerInstance
            : nullptr;
    }
    void* GetCompositor() const
    {
        const size_t index = (g_buildNumber < os_build::build_w11_22h2) ? 5 : 6;
        const auto* field = reinterpret_cast<void* const*>(this) + index;
        return IsReadableMemory(field, sizeof(void*)) ? *field : nullptr;
    }
    double GetAnimationTime() const
    {
        size_t index = 32;
        if (g_buildNumber < os_build::build_w11_21h2)
        {
            index = 40;
        }
        else if (g_buildNumber < os_build::build_w11_22h2)
        {
            index = 31;
        }
        else if (g_buildNumber < os_build::build_w11_24h2)
        {
            index = 33;
        }
        const auto* field = reinterpret_cast<double const*>(this) + index;
        return IsReadableMemory(field, sizeof(double)) ? *field : 0.0;
    }
};

struct AnimationData 
{
    CMatrixTransform3dProxy *matrix;
    CEffectGroupProxy *effect;
    CEffectGroupProxy *emptyEffect;
    WindowAnimationType currentAnimationType;
    RECT previousRect;
};

struct TransitionAnimationData
{
    CMatrixTransform3dProxy *matrix;
    CEffectGroupProxy *effect;
    double startTime;
};

std::mutex g_mapsMutex;
std::unordered_map<CTopLevelWindow3D*, AnimationData> g_windowMap{};
std::unordered_map<CAnimatedTransitionVisual*, TransitionAnimationData> g_transitionVisualMap{};

static void ReleaseAnimationDataProxies(AnimationData& animData)
{
    if (animData.matrix)
    {
        animData.matrix->Release();
        animData.matrix = nullptr;
    }
    if (animData.effect)
    {
        animData.effect->Release();
        animData.effect = nullptr;
    }
    if (animData.emptyEffect)
    {
        animData.emptyEffect->Release();
        animData.emptyEffect = nullptr;
    }
}

static void ReleaseTransitionAnimationDataProxies(TransitionAnimationData& animData)
{
    if (animData.matrix)
    {
        animData.matrix->Release();
        animData.matrix = nullptr;
    }
    if (animData.effect)
    {
        animData.effect->Release();
        animData.effect = nullptr;
    }
}

HRESULT (*CCompositor_CreateProxy_CMatrixTransform3dProxy)(void *, CMatrixTransform3dProxy **); 
HRESULT (*CCompositor_CreateProxy_CEffectGroupProxy)(void *, CEffectGroupProxy **);
HRESULT (*CMatrixTransform3dProxy_Update)(CMatrixTransform3dProxy *, D3DMATRIX *);
HRESULT (*CEffectGroupProxy_Update)(void *, double, unsigned int, const void *);
HRESULT (*CVisualProxy_SetEffect)(void *, void *);
void (*CVisual_SetDirtyFlags)(CVisual *, DWORD);

static void CleanupAllTrackedProxiesOnCompositorThread()
{
    if (!g_pendingCompositorCleanup.exchange(false, std::memory_order_acq_rel))
    {
        return;
    }

    decltype(g_windowMap) windowMap;
    decltype(g_transitionVisualMap) transitionVisualMap;
    {
        std::lock_guard<std::mutex> lock(g_mapsMutex);
        windowMap.swap(g_windowMap);
        transitionVisualMap.swap(g_transitionVisualMap);
    }

    for (auto& [window3d, animData] : windowMap)
    {
        if (window3d && CVisualProxy_SetEffect && animData.emptyEffect)
        {
            if (auto visualProxy = window3d->GetVisualProxy())
            {
                CVisualProxy_SetEffect(visualProxy, animData.emptyEffect);
            }
        }
        ReleaseAnimationDataProxies(animData);
    }
    for (auto& [visual, animData] : transitionVisualMap)
    {
        if (visual && CVisualProxy_SetEffect)
        {
            if (auto innerVisual = visual->GetVisual())
            {
                if (auto visualProxy = innerVisual->GetVisualProxy())
                {
                    CVisualProxy_SetEffect(visualProxy, nullptr);
                }
            }
        }
        ReleaseTransitionAnimationDataProxies(animData);
    }

    g_compositorCleanupDone.store(true, std::memory_order_release);
}

D2D1::Matrix4x4F MakePerspective()
{
    float depth = 1.01f;
    auto projection = D2D1::Matrix4x4F::PerspectiveProjection(depth);

    if (g_fScaleShrink.load(std::memory_order_relaxed))
        return D2D1::Matrix4x4F::Scale(1.f / depth, 1.f / depth, 1.f) * projection;

    return projection;
}

D2D1::Matrix4x4F BuildMatrix(float *opacity, WindowAnimationType animationType, float timelineProgress, RECT rc, RECT rcMinimize)
{
    float width = static_cast<float>(rc.right) - static_cast<float>(rc.left);
    float height = static_cast<float>(rc.bottom)- static_cast<float>(rc.top);
    if (width <= 0.f || height <= 0.f)
    {
        *opacity = 1.f;
        return D2D1::Matrix4x4F();
    }

    D2D1::Matrix4x4F matrixModel = D2D1::Matrix4x4F();
    D2D1::Matrix4x4F matrixCamera = D2D1::Matrix4x4F();
    D2D1::Matrix4x4F matrixOffset = D2D1::Matrix4x4F();

    if (animationType == WindowAnimationType::AnimationOpen || animationType == WindowAnimationType::AnimationClose)
    {
        bool open = animationType == WindowAnimationType::AnimationOpen;

        float ease = open ? sqrtf(timelineProgress) : 1.f - sqrtf(1.0f - timelineProgress);
        float invEase = 1.f - ease;

        float pitch = open ? invEase * 5.f : ease * -5.f;
        float yaw = open ? 0.f : ease * -2.f;

        float pivotY = open ? .5f : 1.f;
        float zTrans = open ? invEase * .1f : 0.f;
        float yTrans = open ? invEase * -.017f : 0.f;
        
        *opacity = open ? ease : 1.f - timelineProgress;
        
        matrixModel =
        {
            D2D1::Matrix4x4F::Scale(1.f / width, 1.f / height, 1.f) *
            D2D1::Matrix4x4F::Translation(0.f, -pivotY, 0.f) *
            D2D1::Matrix4x4F::RotationX(pitch) *
            D2D1::Matrix4x4F::RotationY(yaw) *
            D2D1::Matrix4x4F::Translation(0.f, pivotY + yTrans, zTrans) *
            D2D1::Matrix4x4F::Scale(width, height, 1.f)
        };
        matrixCamera =
        {
            D2D1::Matrix4x4F::Translation(-width / 2.f, -height / 2.f, .0f) *
            D2D1::Matrix4x4F::Scale(1.f, 1.f, -1.f) * 
            MakePerspective() *
            D2D1::Matrix4x4F::Translation(width / 2.f, height / 2.f, 0.f)
        };
    }
    else if (animationType == WindowAnimationType::AnimationMinimize || animationType == WindowAnimationType::AnimationRestoreFromMinimized)
    {
        bool minimize = animationType == WindowAnimationType::AnimationMinimize;
        float cv = minimize ? 1.f - timelineProgress : 1.f - sqrtf(1.f - timelineProgress);
        float v1 = minimize ? timelineProgress : 1.f - cv;

        float finalW = static_cast<float>(rcMinimize.right  - rcMinimize.left) * .6f;
        float finalH = finalW * (height / width);
        float finalX = static_cast<float>(rcMinimize.left) + (finalW * .3f);
        float finalY = static_cast<float>(rcMinimize.top) - finalH;

        float curW = (1.f - v1) * width + v1 * finalW;
        float curH = (1.f - v1) * height + v1 * finalH;
        float curX = (1.f - v1) * static_cast<float>(rc.left) + v1 * finalX;
        float curY = (1.f - v1) * static_cast<float>(rc.top) + v1 * finalY;

        *opacity = minimize ? cv * .85f : cv;

        const bool windows81 = g_fWindows81.load(std::memory_order_relaxed);
        float pitch = windows81 ? 0.f : v1 * -5.f;
        float yaw = windows81 ? 0.f : v1 * -8.f;
        float roll = windows81 ? 0.f : v1 * -1.f;

        matrixModel =
        {
            D2D1::Matrix4x4F::Scale(1.f / width, 1.f / height, 1.f) *
            D2D1::Matrix4x4F::Translation(0.f, -1.f, 0.f) *
            D2D1::Matrix4x4F::RotationZ(roll) *
            D2D1::Matrix4x4F::RotationX(pitch) *
            D2D1::Matrix4x4F::RotationY(yaw) *
            D2D1::Matrix4x4F::Translation(0.f, 1.f, 0.f) *
            D2D1::Matrix4x4F::Scale(curW, curH, 1.f)
        };

        float camX = width / 2.0f, camY = height / 2.0f;

        matrixCamera =
        {
            D2D1::Matrix4x4F::Translation(-camX, -camY, 0.f) *
            D2D1::Matrix4x4F::Scale(1.f, 1.f, -1.f) *
            MakePerspective() *
            D2D1::Matrix4x4F::Translation(camX, camY, 0.f)
        };

        matrixOffset = D2D1::Matrix4x4F::Translation(curX - static_cast<float>(rc.left), curY - static_cast<float>(rc.top), 0.f);
    }

    return
    {
        D2D1::Matrix4x4F::Translation(-static_cast<float>(rc.left), -static_cast<float>(rc.top), 0.f) *
        matrixModel *
        matrixCamera *
        matrixOffset *
        D2D1::Matrix4x4F::Translation(static_cast<float>(rc.left), static_cast<float>(rc.top), 0.f)
    };
}

void UpdateTransitionVisual(CAnimatedTransitionVisual *pThis, TransitionAnimationData& animData)
{
    if (!animData.matrix || !animData.effect)
    {
        return;
    }

    auto desktopManager = CDesktopManager::GetInstance();
    if (!desktopManager)
    {
        return;
    }
    const RECT* beginRect = pThis->GetBeginRect();
    if (!beginRect)
    {
        return;
    }
    auto windowRect = *beginRect;
    double animationTime = desktopManager->GetAnimationTime();
    if (animData.startTime < 0.f)
        animData.startTime = animationTime;
    double progress = (animationTime - animData.startTime) / .166f;
    float timelineProgress = static_cast<float>(std::max(0.0, std::min(1.0, progress)));
    float opacity = 0.f;
    RECT rc = {};
    auto matrix = BuildMatrix(&opacity, WindowAnimationType::AnimationClose, timelineProgress, windowRect, rc);

    if (HRESULT hr = CMatrixTransform3dProxy_Update(animData.matrix, reinterpret_cast<D3DMATRIX*>(&matrix)); FAILED(hr))
    {
        ModLog(L"Failed to update matrix transform 3d proxy: %x", hr);
        return;
    }

    if (HRESULT hr = CEffectGroupProxy_Update(animData.effect, static_cast<double>(opacity), 0, animData.matrix); FAILED(hr))
    {
        ModLog(L"Failed to update effect group proxy: %x", hr);
        return;
    }

    auto visual = pThis->GetVisual();
    auto visualProxy = visual ? visual->GetVisualProxy() : nullptr;
    if (!visualProxy)
    {
        return;
    }

    if (HRESULT hr = CVisualProxy_SetEffect(visualProxy, animData.effect); FAILED(hr))
    {
        ModLog(L"Failed to set effect to visual proxy: %x", hr);
        return;
    }

}

HRESULT (*CTopLevelWindow3D_StartAnimation_orig)(CTopLevelWindow3D *pThis, WindowAnimationType);
HRESULT CTopLevelWindow3D_StartAnimation_hook(CTopLevelWindow3D *pThis, WindowAnimationType currentAnimationType)
{
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (g_hookDrain.IsUnloading())
    {
        if (g_pendingCompositorCleanup.load(std::memory_order_acquire))
        {
            CleanupAllTrackedProxiesOnCompositorThread();
        }
        return CTopLevelWindow3D_StartAnimation_orig(pThis, currentAnimationType);
    }
    auto data = pThis ? pThis->GetData() : nullptr;
    const RECT* dataWindowRect = data ? data->GetWindowRect() : nullptr;
    RECT previousRect = dataWindowRect ? *dataWindowRect : RECT{};
    auto desktopManager = CDesktopManager::GetInstance();
    auto compositor = desktopManager ? desktopManager->GetCompositor() : nullptr;

    HRESULT hr = CTopLevelWindow3D_StartAnimation_orig(pThis, currentAnimationType);
    if (FAILED(hr) || !pThis || g_hookDrain.IsUnloading())
    {
        return hr;
    }

    const bool isTrackedAnimation =
        currentAnimationType == WindowAnimationType::AnimationOpen ||
        currentAnimationType == WindowAnimationType::AnimationClose ||
        currentAnimationType == WindowAnimationType::AnimationMinimize ||
        currentAnimationType == WindowAnimationType::AnimationRestoreFromMinimized;

    bool needEmptyEffect = false;
    bool needMatrix = false;
    bool needEffect = false;
    {
        std::lock_guard<std::mutex> lock(g_mapsMutex);
        if (g_hookDrain.IsUnloading())
        {
            return hr;
        }
        auto it = g_windowMap.find(pThis);
        const AnimationData* existing = (it != g_windowMap.end()) ? &it->second : nullptr;
        needEmptyEffect = compositor && (!existing || !existing->emptyEffect);
        needMatrix = isTrackedAnimation && compositor && (!existing || !existing->matrix);
        needEffect = isTrackedAnimation && compositor && (!existing || !existing->effect);
    }

    // Create any missing DWM proxies outside g_mapsMutex so reentrant DWM
    // callbacks cannot deadlock on the non-recursive mutex.
    CEffectGroupProxy* newEmptyEffect = nullptr;
    CMatrixTransform3dProxy* newMatrix = nullptr;
    CEffectGroupProxy* newEffect = nullptr;

    auto releaseNewProxies = [&]() {
        if (newEmptyEffect)
        {
            newEmptyEffect->Release();
            newEmptyEffect = nullptr;
        }
        if (newMatrix)
        {
            newMatrix->Release();
            newMatrix = nullptr;
        }
        if (newEffect)
        {
            newEffect->Release();
            newEffect = nullptr;
        }
    };

    // Windows 10 2004-22H2 doesn't check if the effect group is null so we have to do some bullshit
    if (needEmptyEffect)
    {
        if (HRESULT createHr = CCompositor_CreateProxy_CEffectGroupProxy(compositor, &newEmptyEffect); FAILED(createHr))
        {
            ModLog(L"Failed to create effect group proxy: %x", createHr);
            releaseNewProxies();
            return hr;
        }
    }
    if (needMatrix)
    {
        if (HRESULT createHr = CCompositor_CreateProxy_CMatrixTransform3dProxy(compositor, &newMatrix); FAILED(createHr))
        {
            ModLog(L"Failed to create matrix transform 3d proxy: %x", createHr);
            releaseNewProxies();
            return hr;
        }
    }
    if (needEffect)
    {
        if (HRESULT createHr = CCompositor_CreateProxy_CEffectGroupProxy(compositor, &newEffect); FAILED(createHr))
        {
            ModLog(L"Failed to create effect group proxy: %x", createHr);
            releaseNewProxies();
            return hr;
        }
    }

    CEffectGroupProxy* effectToSet = nullptr;
    {
        std::lock_guard<std::mutex> lock(g_mapsMutex);
        if (!g_hookDrain.IsUnloading())
        {
            auto it = g_windowMap.find(pThis);
            if (it == g_windowMap.end() && !newEmptyEffect && !newMatrix && !newEffect)
            {
                return hr;
            }
            auto& animData = (it != g_windowMap.end()) ? it->second : g_windowMap[pThis];
            if (newEmptyEffect && !animData.emptyEffect)
            {
                animData.emptyEffect = newEmptyEffect;
                newEmptyEffect = nullptr;
            }
            if (newMatrix && !animData.matrix)
            {
                animData.matrix = newMatrix;
                newMatrix = nullptr;
            }
            if (newEffect && !animData.effect)
            {
                animData.effect = newEffect;
                newEffect = nullptr;
            }

            if (!isTrackedAnimation)
    {
        std::lock_guard<std::mutex> lock(g_mapsMutex);
        if (!g_hookDrain.IsUnloading())
        {
            auto it = g_windowMap.find(pThis);
            if (it != g_windowMap.end())
            {
                it->second.currentAnimationType = currentAnimationType;
            }
        }
    }

    if (isTrackedAnimation)
            {
                effectToSet = animData.effect;
            }
            else
            {
                effectToSet = animData.emptyEffect;
            }
            if (effectToSet)
            {
                effectToSet->AddRef();
            }
        }
    }

    // Release any unused/duplicate proxies outside the lock.
    releaseNewProxies();

    if (!effectToSet)
    {
        return hr;
    }

    struct EffectGuard
    {
        CEffectGroupProxy* effect;
        ~EffectGuard()
        {
            if (effect)
            {
                effect->Release();
            }
        }
    } effectGuard{effectToSet};

    auto visualProxy = pThis->GetVisualProxy();
    if (!visualProxy)
    {
        return hr;
    }

    if (HRESULT setHr = CVisualProxy_SetEffect(visualProxy, effectToSet); FAILED(setHr))
    {
        ModLog(L"Failed to set effect to visual proxy: %x", setHr);
        return hr;
    }

    if (!isTrackedAnimation)
    {
        std::lock_guard<std::mutex> lock(g_mapsMutex);
        if (!g_hookDrain.IsUnloading())
        {
            auto it = g_windowMap.find(pThis);
            if (it != g_windowMap.end())
            {
                it->second.currentAnimationType = currentAnimationType;
            }
        }
    }

    if (isTrackedAnimation)
    {
        {
            std::lock_guard<std::mutex> lock(g_mapsMutex);
            if (!g_hookDrain.IsUnloading())
            {
                auto it = g_windowMap.find(pThis);
                if (it != g_windowMap.end())
                {
                    it->second.previousRect = previousRect; // save previous rect for minimize
                    it->second.currentAnimationType = currentAnimationType;
                }
            }
        }

        if (auto timeline = pThis->GetAnimationTimeline(); timeline)
        {
            if (double* duration = timeline->GetDurationValue())
            {
                switch (currentAnimationType)
                {
                    case WindowAnimationType::AnimationOpen:
                    case WindowAnimationType::AnimationMinimize:
                    case WindowAnimationType::AnimationRestoreFromMinimized:
                        *duration = .25f;
                        break;
                    case WindowAnimationType::AnimationClose:
                        *duration = .166f;
                        break;
                    default:
                        break;
                }
            }
        }
    }

    return hr;
}

void (*CTopLevelWindow3D_Destructor_orig)(CTopLevelWindow3D *);
void CTopLevelWindow3D_Destructor_hook(CTopLevelWindow3D *pThis)
{
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
	AnimationData removedData{};
	bool hasRemovedData = false;
	{
		std::lock_guard<std::mutex> lock(g_mapsMutex);
		auto it = g_windowMap.find(pThis);
		if (it != g_windowMap.end())
		{
			removedData = it->second;
			hasRemovedData = true;
			g_windowMap.erase(it);
		}
	}
	if (hasRemovedData)
	{
		ReleaseAnimationDataProxies(removedData);
	}
    if (g_hookDrain.IsUnloading() &&
        g_pendingCompositorCleanup.load(std::memory_order_acquire))
    {
        CleanupAllTrackedProxiesOnCompositorThread();
    }
    
    CTopLevelWindow3D_Destructor_orig(pThis);
}

HRESULT (*CTopLevelWindow3D_UpdateAnimatedResources_orig)(CTopLevelWindow3D *);
HRESULT CTopLevelWindow3D_UpdateAnimatedResources_hook(CTopLevelWindow3D *pThis)
{
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (g_hookDrain.IsUnloading())
    {
        if (g_pendingCompositorCleanup.load(std::memory_order_acquire))
        {
            CleanupAllTrackedProxiesOnCompositorThread();
        }
        return CTopLevelWindow3D_UpdateAnimatedResources_orig(pThis);
    }
    if (!pThis)
    {
        return CTopLevelWindow3D_UpdateAnimatedResources_orig(pThis);
    }

    AnimationData animData{};
    bool hasAnimData = false;
    {
        std::lock_guard<std::mutex> lock(g_mapsMutex);
        if (!g_hookDrain.IsUnloading())
        {
            auto it = g_windowMap.find(pThis);
            if (it != g_windowMap.end() && it->second.matrix && it->second.effect)
            {
                animData = it->second;
                animData.matrix->AddRef();
                animData.effect->AddRef();
                hasAnimData = true;
            }
        }
    }
    if (!hasAnimData)
    {
        return CTopLevelWindow3D_UpdateAnimatedResources_orig(pThis);
    }

    struct ProxyGuard
    {
        CMatrixTransform3dProxy *matrix;
        CEffectGroupProxy *effect;
        ~ProxyGuard()
        {
            if (matrix) matrix->Release();
            if (effect) effect->Release();
        }
    } proxyGuard{animData.matrix, animData.effect};

    auto data = pThis->GetData();
    auto timeline = pThis->GetAnimationTimeline();
    if (!data || !timeline)
    {
        return CTopLevelWindow3D_UpdateAnimatedResources_orig(pThis);
    }

    const RECT* dataWindowRect = data->GetWindowRect();
    const RECT* minimizeRectPtr = pThis->GetMinimizeRect();
    if ((!dataWindowRect && animData.currentAnimationType != WindowAnimationType::AnimationMinimize) || !minimizeRectPtr)
    {
        return CTopLevelWindow3D_UpdateAnimatedResources_orig(pThis);
    }
    auto windowRect = animData.currentAnimationType == WindowAnimationType::AnimationMinimize ? animData.previousRect : *dataWindowRect;
    auto minimizeRect = *minimizeRectPtr;
    float timelineProgress = static_cast<float>(std::max(0.0, std::min(1.0, timeline->GetCurrentValue())));
    float opacity = 0.f;

    auto matrix = BuildMatrix(&opacity, animData.currentAnimationType, timelineProgress, windowRect, minimizeRect);

    if (HRESULT hr = CMatrixTransform3dProxy_Update(animData.matrix, reinterpret_cast<D3DMATRIX*>(&matrix)); SUCCEEDED(hr))
    {
        CEffectGroupProxy_Update(animData.effect, static_cast<double>(opacity), 0, animData.matrix);
    }

    return CTopLevelWindow3D_UpdateAnimatedResources_orig(pThis);
}

HRESULT (*CTopLevelWindow3D_CreateTimelineForTransform_orig)(CTopLevelWindow3D *pThis, UINT eWindowTransformAttribute, float, float, float, void *);
HRESULT CTopLevelWindow3D_CreateTimelineForTransform_hook(CTopLevelWindow3D *pThis, UINT eWindowTransformAttribute, float f1, float f2, float f3, void *pInterpolationOrMode)
{
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (g_hookDrain.IsUnloading())
    {
        if (g_pendingCompositorCleanup.load(std::memory_order_acquire))
        {
            CleanupAllTrackedProxiesOnCompositorThread();
        }
        return CTopLevelWindow3D_CreateTimelineForTransform_orig(pThis, eWindowTransformAttribute, f1, f2, f3, pInterpolationOrMode);
    }
    if (!pThis)
    {
        return CTopLevelWindow3D_CreateTimelineForTransform_orig(pThis, eWindowTransformAttribute, f1, f2, f3, pInterpolationOrMode);
    }
    WindowAnimationType currentAnimationType = pThis->GetCurrentAnimationType();
    if (currentAnimationType == WindowAnimationType::AnimationOpen || currentAnimationType == WindowAnimationType::AnimationClose ||
        currentAnimationType == WindowAnimationType::AnimationMinimize || currentAnimationType == WindowAnimationType::AnimationRestoreFromMinimized
    )
    {
        return S_OK;
    }
    return CTopLevelWindow3D_CreateTimelineForTransform_orig(pThis, eWindowTransformAttribute, f1, f2, f3, pInterpolationOrMode);
}

HRESULT (*CAnimatedTransitionVisual_OnStoryboardBegin_orig)(CAnimatedTransitionVisual *, UINT);
HRESULT CAnimatedTransitionVisual_OnStoryboardBegin_hook(CAnimatedTransitionVisual *pThis, UINT uStoryboard)
{
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (g_hookDrain.IsUnloading())
    {
        if (g_pendingCompositorCleanup.load(std::memory_order_acquire))
        {
            CleanupAllTrackedProxiesOnCompositorThread();
        }
        return CAnimatedTransitionVisual_OnStoryboardBegin_orig(pThis, uStoryboard);
    }
    auto desktopManager = CDesktopManager::GetInstance();
    auto compositor = desktopManager ? desktopManager->GetCompositor() : nullptr;

    HRESULT hr = CAnimatedTransitionVisual_OnStoryboardBegin_orig(pThis, uStoryboard);

    if (!pThis || g_hookDrain.IsUnloading() || pThis->GetStoryboardId() != 50) // 50 = Window close
    {
        return hr;
    }

    bool needMatrix = false;
    bool needEffect = false;
    {
        std::lock_guard<std::mutex> lock(g_mapsMutex);
        if (g_hookDrain.IsUnloading())
        {
            return hr;
        }
        auto it = g_transitionVisualMap.find(pThis);
        const bool hasMatrix = (it != g_transitionVisualMap.end() && it->second.matrix != nullptr);
        const bool hasEffect = (it != g_transitionVisualMap.end() && it->second.effect != nullptr);
        if (!compositor && (!hasMatrix || !hasEffect))
        {
            return hr;
        }
        needMatrix = !hasMatrix;
        needEffect = !hasEffect;
    }

    CMatrixTransform3dProxy* newMatrix = nullptr;
    CEffectGroupProxy* newEffect = nullptr;
    auto releaseNewProxies = [&]() {
        if (newMatrix)
        {
            newMatrix->Release();
            newMatrix = nullptr;
        }
        if (newEffect)
        {
            newEffect->Release();
            newEffect = nullptr;
        }
    };

    if (needMatrix)
    {
        if (HRESULT createHr = CCompositor_CreateProxy_CMatrixTransform3dProxy(compositor, &newMatrix); FAILED(createHr))
        {
            ModLog(L"Failed to create matrix transform 3d proxy: %x", createHr);
            releaseNewProxies();
            return hr;
        }
    }
    if (needEffect)
    {
        if (HRESULT createHr = CCompositor_CreateProxy_CEffectGroupProxy(compositor, &newEffect); FAILED(createHr))
        {
            ModLog(L"Failed to create effect group proxy: %x", createHr);
            releaseNewProxies();
            return hr;
        }
    }

    TransitionAnimationData localData{};
    bool hasLocalData = false;
    {
        std::lock_guard<std::mutex> lock(g_mapsMutex);
        if (!g_hookDrain.IsUnloading())
        {
            auto it = g_transitionVisualMap.find(pThis);
            const bool haveMatrix = (it != g_transitionVisualMap.end() && it->second.matrix != nullptr) || newMatrix != nullptr;
            const bool haveEffect = (it != g_transitionVisualMap.end() && it->second.effect != nullptr) || newEffect != nullptr;
            if (haveMatrix && haveEffect)
            {
                auto& animData = (it != g_transitionVisualMap.end()) ? it->second : g_transitionVisualMap[pThis];
                if (newMatrix && !animData.matrix)
                {
                    animData.matrix = newMatrix;
                    newMatrix = nullptr;
                }
                if (newEffect && !animData.effect)
                {
                    animData.effect = newEffect;
                    newEffect = nullptr;
                }
                animData.startTime = -1.0f;
                localData = animData;
                if (localData.matrix) localData.matrix->AddRef();
                if (localData.effect) localData.effect->AddRef();
                hasLocalData = true;
            }
        }
    }
    releaseNewProxies();

    if (hasLocalData)
    {
        struct ProxyGuard
        {
            CMatrixTransform3dProxy* matrix;
            CEffectGroupProxy* effect;
            ~ProxyGuard()
            {
                if (matrix) matrix->Release();
                if (effect) effect->Release();
            }
        } proxyGuard{localData.matrix, localData.effect};

        UpdateTransitionVisual(pThis, localData);
        if (localData.startTime >= 0.f)
        {
            std::lock_guard<std::mutex> lock(g_mapsMutex);
            if (!g_hookDrain.IsUnloading())
            {
                auto it = g_transitionVisualMap.find(pThis);
                if (it != g_transitionVisualMap.end() && it->second.startTime < 0.f)
                {
                    it->second.startTime = localData.startTime;
                }
            }
        }
    }

    return hr;
}

HRESULT (*CAnimatedTransitionVisual_UpdateGeometry2DAndOpacity_orig)(CAnimatedTransitionVisual *);
HRESULT CAnimatedTransitionVisual_UpdateGeometry2DAndOpacity_hook(CAnimatedTransitionVisual *pThis)
{
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (g_hookDrain.IsUnloading())
    {
        if (g_pendingCompositorCleanup.load(std::memory_order_acquire))
        {
            CleanupAllTrackedProxiesOnCompositorThread();
        }
        return CAnimatedTransitionVisual_UpdateGeometry2DAndOpacity_orig(pThis);
    }
    if (pThis)
    {
        TransitionAnimationData localData{};
        bool hasLocalData = false;
        {
            std::lock_guard<std::mutex> lock(g_mapsMutex);
            if (!g_hookDrain.IsUnloading())
            {
                auto it = g_transitionVisualMap.find(pThis);
                if (it != g_transitionVisualMap.end())
                {
                    localData = it->second;
                    if (localData.matrix) localData.matrix->AddRef();
                    if (localData.effect) localData.effect->AddRef();
                    hasLocalData = true;
                }
            }
        }
        if (hasLocalData)
        {
            struct ProxyGuard
            {
                CMatrixTransform3dProxy* matrix;
                CEffectGroupProxy* effect;
                ~ProxyGuard()
                {
                    if (matrix) matrix->Release();
                    if (effect) effect->Release();
                }
            } proxyGuard{localData.matrix, localData.effect};

            const bool wasUnstarted = localData.startTime < 0.f;
            UpdateTransitionVisual(pThis, localData);
            if (wasUnstarted && localData.startTime >= 0.f)
            {
                std::lock_guard<std::mutex> lock(g_mapsMutex);
                if (!g_hookDrain.IsUnloading())
                {
                    auto it = g_transitionVisualMap.find(pThis);
                    if (it != g_transitionVisualMap.end() && it->second.startTime < 0.f)
                    {
                        it->second.startTime = localData.startTime;
                    }
                }
            }
        }
    }

    return CAnimatedTransitionVisual_UpdateGeometry2DAndOpacity_orig(pThis);
}

HRESULT (*CAnimatedTransitionVisual_Scale2D_orig)(CAnimatedTransitionVisual *, const void *);
HRESULT CAnimatedTransitionVisual_Scale2D_hook(CAnimatedTransitionVisual *pThis, const void *pTransform)
{
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (g_hookDrain.IsUnloading())
    {
        if (g_pendingCompositorCleanup.load(std::memory_order_acquire))
        {
            CleanupAllTrackedProxiesOnCompositorThread();
        }
        return CAnimatedTransitionVisual_Scale2D_orig(pThis, pTransform);
    }
    if (!pThis)
    {
        return CAnimatedTransitionVisual_Scale2D_orig(pThis, pTransform);
    }

    bool tracked = false;
    {
        std::lock_guard<std::mutex> lock(g_mapsMutex);
        if (!g_hookDrain.IsUnloading())
        {
            tracked = g_transitionVisualMap.find(pThis) != g_transitionVisualMap.end();
        }
    }
    if (tracked)
    {
        if (auto visual = pThis->GetVisual())
        {
            CVisual_SetDirtyFlags(visual, 0x1000);
        }
        return S_OK;
    }

    return CAnimatedTransitionVisual_Scale2D_orig(pThis, pTransform);
}

HRESULT (*CAnimatedTransitionVisual_Opacity_orig)(CAnimatedTransitionVisual *, const TA_TRANSFORM_OPACITY *);
HRESULT CAnimatedTransitionVisual_Opacity_hook(CAnimatedTransitionVisual *pThis, const TA_TRANSFORM_OPACITY *pTransform)
{
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (g_hookDrain.IsUnloading())
    {
        if (g_pendingCompositorCleanup.load(std::memory_order_acquire))
        {
            CleanupAllTrackedProxiesOnCompositorThread();
        }
        return CAnimatedTransitionVisual_Opacity_orig(pThis, pTransform);
    }
    if (!pThis || !pTransform)
    {
        return CAnimatedTransitionVisual_Opacity_orig(pThis, pTransform);
    }

    bool tracked = false;
    {
        std::lock_guard<std::mutex> lock(g_mapsMutex);
        if (!g_hookDrain.IsUnloading())
        {
            tracked = g_transitionVisualMap.find(pThis) != g_transitionVisualMap.end();
        }
    }
    if (tracked)
    {
        TA_TRANSFORM_OPACITY transform = *pTransform;
        transform.rOpacity = 1.0f;
        return CAnimatedTransitionVisual_Opacity_orig(pThis, &transform);
    }

    return CAnimatedTransitionVisual_Opacity_orig(pThis, pTransform);
}

void (*CAnimatedTransitionVisual_Destructor_orig)(CAnimatedTransitionVisual *);
void CAnimatedTransitionVisual_Destructor_hook(CAnimatedTransitionVisual *pThis)
{
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    TransitionAnimationData removedData{};
    bool hasRemovedData = false;
    {
        std::lock_guard<std::mutex> lock(g_mapsMutex);
        auto it = g_transitionVisualMap.find(pThis);
        if (it != g_transitionVisualMap.end())
        {
            removedData = it->second;
            hasRemovedData = true;
            g_transitionVisualMap.erase(it);
        }
    }
    if (hasRemovedData)
    {
        ReleaseTransitionAnimationDataProxies(removedData);
    }
    if (g_hookDrain.IsUnloading() &&
        g_pendingCompositorCleanup.load(std::memory_order_acquire))
    {
        CleanupAllTrackedProxiesOnCompositorThread();
    }

    CAnimatedTransitionVisual_Destructor_orig(pThis);
}

using CVisual_RenderRecursive_t = HRESULT(__cdecl*)(CVisual* pThis);
CVisual_RenderRecursive_t CVisual_RenderRecursive_orig = nullptr;

HRESULT __cdecl CVisual_RenderRecursive_hook(CVisual* pThis)
{
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (g_pendingCompositorCleanup.load(std::memory_order_acquire))
    {
        CleanupAllTrackedProxiesOnCompositorThread();
    }
    return CVisual_RenderRecursive_orig(pThis);
}

// ---------------------------------------------------------------------------
// Windhawk Lifecycle
// ---------------------------------------------------------------------------

BOOL Wh_ModInit() 
{
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModInit: file logging active");
    ModLog(L"Init");

    // Avoid synchronous EventLog RPC (EvtQuery/EvtNext) during dwm.exe init
    // so composition startup is never stalled waiting on EventLog.

    RTL_OSVERSIONINFOW osVersion = {};
    osVersion.dwOSVersionInfoSize = sizeof(osVersion);
    if (RtlGetVersion(&osVersion) != 0)
    {
        ModLog(L"RtlGetVersion failed");
        return FALSE;
    }
    g_buildNumber = osVersion.dwBuildNumber;
    if (g_buildNumber < os_build::build_w10_2004)
    {
        ModLog(L"Unsupported Windows build: %lu (minimum supported: %lu)",
               g_buildNumber,
               static_cast<ULONG>(os_build::build_w10_2004));
        return FALSE;
    }
    if (g_buildNumber > os_build::build_w11_25h2)
    {
        ModLog(L"Unsupported Windows build %lu (maximum verified build: %lu); refusing to proceed with unverified offsets",
               g_buildNumber,
               static_cast<ULONG>(os_build::build_w11_25h2));
        return FALSE;
    }

    g_hookDrain.Reset();
    g_pendingCompositorCleanup.store(false, std::memory_order_release);
    g_compositorCleanupDone.store(true, std::memory_order_release);
    g_fWindows81.store(Wh_GetIntSetting(L"windows81") != 0, std::memory_order_relaxed);
    g_fScaleShrink.store(Wh_GetIntSetting(L"scaleshrink") != 0, std::memory_order_relaxed);

    ModLog(L"Build number: %d", g_buildNumber);

    const WindhawkUtils::SYMBOL_HOOK udwmDllHooks[] = 
    {
        {
            {
                L"private: long __cdecl CTopLevelWindow3D::StartAnimation(enum CTopLevelWindow3D::WindowAnimationType)",
                L"public: long __cdecl CTopLevelWindow3D::StartAnimation(enum CTopLevelWindow3D::WindowAnimationType)"
            },
            &CTopLevelWindow3D_StartAnimation_orig,
            CTopLevelWindow3D_StartAnimation_hook,
            false
        },
        {
            {
                L"protected: virtual __cdecl CTopLevelWindow3D::~CTopLevelWindow3D(void)"
            },
            &CTopLevelWindow3D_Destructor_orig,
            CTopLevelWindow3D_Destructor_hook,
            false
        },
        {
            {
                L"private: long __cdecl CTopLevelWindow3D::UpdateAnimatedResources(void)"
            },
            &CTopLevelWindow3D_UpdateAnimatedResources_orig,
            CTopLevelWindow3D_UpdateAnimatedResources_hook,
            false
        },
        {
            {
                L"private: long __cdecl CTopLevelWindow3D::CreateTimelineForTransform(enum CTopLevelWindow3D::WindowTransformAttribute,float,float,float,enum InterpolationMode)",
                L"private: long __cdecl CTopLevelWindow3D::CreateTimelineForTransform(enum CTopLevelWindow3D::WindowTransformAttribute,float,float,float,struct InterpolationParameters const &)"
            },
            &CTopLevelWindow3D_CreateTimelineForTransform_orig,
            CTopLevelWindow3D_CreateTimelineForTransform_hook,
            false
        },
        {
            {
                L"public: virtual long __cdecl CAnimatedTransitionVisual::OnStoryboardBegin(unsigned int)"
            },
            &CAnimatedTransitionVisual_OnStoryboardBegin_orig,
            CAnimatedTransitionVisual_OnStoryboardBegin_hook,
            false
        },
        {
            {
                L"protected: long __cdecl CAnimatedTransitionVisual::UpdateGeometry2DAndOpacity(void)"
            },
            &CAnimatedTransitionVisual_UpdateGeometry2DAndOpacity_orig,
            CAnimatedTransitionVisual_UpdateGeometry2DAndOpacity_hook,
            false
        },
        {
            {
                L"protected: virtual __cdecl CAnimatedTransitionVisual::~CAnimatedTransitionVisual(void)"
            },
            &CAnimatedTransitionVisual_Destructor_orig,
            CAnimatedTransitionVisual_Destructor_hook,
            false
        },
        {
            {
                L"public: virtual long __cdecl CAnimatedTransitionVisual::Opacity(struct TA_TRANSFORM_OPACITY const *)"
            },
            &CAnimatedTransitionVisual_Opacity_orig,
            CAnimatedTransitionVisual_Opacity_hook,
            false
        },
        {
            {
                L"public: virtual long __cdecl CAnimatedTransitionVisual::Scale2D(struct TA_TRANSFORM_2D const *)"
            },
            &CAnimatedTransitionVisual_Scale2D_orig,
            CAnimatedTransitionVisual_Scale2D_hook,
            false
        },
        {
            {
                L"protected: long __cdecl CCompositor::CreateProxy<class CMatrixTransform3dProxy>(class CMatrixTransform3dProxy * *)"
            },
            &CCompositor_CreateProxy_CMatrixTransform3dProxy,
            nullptr,
            false
        },
        {
            {
                L"protected: long __cdecl CCompositor::CreateProxy<class CEffectGroupProxy>(class CEffectGroupProxy * *)"
            },
            &CCompositor_CreateProxy_CEffectGroupProxy,
            nullptr,
            false
        },
        {
            {
                L"public: long __cdecl CMatrixTransform3dProxy::Update(struct _D3DMATRIX const &)"
            },
            &CMatrixTransform3dProxy_Update,
            nullptr,
            false,
        },
        {
            {
                L"public: long __cdecl CEffectGroupProxy::Update(double,unsigned int,class CTransform3dGroupProxy const *)"
            },
            &CEffectGroupProxy_Update,
            nullptr,
            false,
        },
        {
            {
                L"public: long __cdecl CVisualProxy::SetEffect(class CResourceProxy *)"
            },
            &CVisualProxy_SetEffect,
            nullptr,
            false,
        },
        {
            {
                L"public: virtual void __cdecl CVisual::SetDirtyFlags(unsigned long)"
            },
            &CVisual_SetDirtyFlags,
            nullptr,
            false
        },
        {
            {
                L"public: virtual long __cdecl CVisual::RenderRecursive(void)"
            },
            &CVisual_RenderRecursive_orig,
            CVisual_RenderRecursive_hook,
            false
        },
        {
            {
                L"private: static class CDesktopManager * CDesktopManager::s_pDesktopManagerInstance"
            },
            &CDesktopManager::s_pDesktopManagerInstance,
            nullptr,
            false
        }
    };

    HMODULE udwmModule = GetModuleHandleW(L"uDWM.dll");
    if (!udwmModule || !WindhawkUtils::HookSymbols(udwmModule, udwmDllHooks, ARRAYSIZE(udwmDllHooks)))
    {
        ModLog(L"Failed to hook uDWM.dll (module=%p)", udwmModule);
        return FALSE;
    }

    return TRUE;
}

void Wh_ModSettingsChanged(void)
{
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModSettingsChanged: reloaded file logger settings");
    g_fWindows81.store(Wh_GetIntSetting(L"windows81") != 0, std::memory_order_relaxed);
    g_fScaleShrink.store(Wh_GetIntSetting(L"scaleshrink") != 0, std::memory_order_relaxed);
}

static void TriggerDwmCompositionFrame()
{
    // Never call dwmapi.dll!DwmFlush() from inside dwm.exe; in-process ALPC
    // back into DWM can stall or deadlock. Prefer RedrawWindow across the
    // desktop tree to schedule an asynchronous composition pass, falling back
    // to InvalidateRect if RedrawWindow is unavailable or fails.
    using RedrawWindow_t = BOOL(WINAPI*)(HWND, const RECT*, HRGN, UINT);
    using InvalidateRect_t = BOOL(WINAPI*)(HWND, const RECT*, BOOL);
    if (HMODULE user32 = GetModuleHandleW(L"user32.dll"))
    {
        bool scheduled = false;
        auto pRedrawWindow = reinterpret_cast<RedrawWindow_t>(
            reinterpret_cast<void*>(GetProcAddress(user32, "RedrawWindow")));
        if (pRedrawWindow)
        {
            scheduled = pRedrawWindow(
                nullptr,
                nullptr,
                nullptr,
                RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_NOERASE) != FALSE;
        }
        if (!scheduled)
        {
            auto pInvalidateRect = reinterpret_cast<InvalidateRect_t>(
                reinterpret_cast<void*>(GetProcAddress(user32, "InvalidateRect")));
            if (pInvalidateRect)
            {
                pInvalidateRect(nullptr, nullptr, FALSE);
            }
        }
    }
}

void Wh_ModBeforeUninit()
{
    ModLog(L"BeforeUninit");

    // Set unloading before inspecting the maps so no in-flight hook can insert
    // a new proxy after hasTrackedProxies is evaluated as false.
    g_hookDrain.BeginUnloading();

    bool hasTrackedProxies = false;
    {
        std::lock_guard<std::mutex> lock(g_mapsMutex);
        hasTrackedProxies = !g_windowMap.empty() || !g_transitionVisualMap.empty();
    }

    if (hasTrackedProxies)
    {
        // Never call CBaseObject::Release() on DWM proxies from the unload thread;
        // request cleanup on DWM's compositor thread while hooks are still active.
        g_compositorCleanupDone.store(false, std::memory_order_release);
        g_pendingCompositorCleanup.store(true, std::memory_order_release);
    }

    if (hasTrackedProxies)
    {
        TriggerDwmCompositionFrame();
        ULONGLONG lastNudge = GetTickCount64();
        const ULONGLONG cleanupDeadline = lastNudge + 300;
        while (!g_compositorCleanupDone.load(std::memory_order_acquire))
        {
            const ULONGLONG now = GetTickCount64();
            if (now >= cleanupDeadline)
            {
                break;
            }
            if (now - lastNudge >= 100)
            {
                TriggerDwmCompositionFrame();
                lastNudge = now;
            }
            Sleep(1);
        }
        g_pendingCompositorCleanup.store(false, std::memory_order_release);
    }

    g_hookDrain.DrainAndPin(L"Wh_ModBeforeUninit");
}

void Wh_ModUninit()
{
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModUninit");
    ModLog(L"Uninit");
    g_hookDrain.BeginUnloading();
    g_pendingCompositorCleanup.store(false, std::memory_order_release);
    // Re-drain after Windhawk removes hooks so any call that entered between
    // Wh_ModBeforeUninit returning and unhooking completing drains safely.
    const bool hooksDrained = g_hookDrain.DrainAndPin(L"Wh_ModUninit");
    if (hooksDrained)
    {
        size_t leakedWindows = 0;
        size_t leakedTransitions = 0;
        {
            std::lock_guard<std::mutex> lock(g_mapsMutex);
            leakedWindows = g_windowMap.size();
            leakedTransitions = g_transitionVisualMap.size();
            // Do not call CBaseObject::Release() on DWM proxies from the unload
            // thread, and do not pin the DLL: these maps only hold native uDWM
            // COM proxy pointers (no callbacks into this module). Pinning the
            // DLL here leaks copies of the mod and pins windhawk.dll across
            // Windhawk upgrades, causing STATUS_INVALID_HANDLE crashes in dwm.
            g_windowMap.clear();
            g_transitionVisualMap.clear();
        }
        if (leakedWindows > 0 || leakedTransitions > 0)
        {
            ModLog(L"Wh_ModUninit: compositor idle during unload; cleared %u window and %u transition entries without pinning",
                   static_cast<unsigned int>(leakedWindows), static_cast<unsigned int>(leakedTransitions));
        }
    }
}
