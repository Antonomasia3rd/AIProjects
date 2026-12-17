#ifndef AIP_TILE_NOTIFICATION_WINRT_INC
#define AIP_TILE_NOTIFICATION_WINRT_INC
#include "tile_notification_payload.h"
#include "winrt_activation.h"
#include <winrt/Windows.Data.Xml.Dom.h>
#include <winrt/Windows.UI.Notifications.h>
#include <winrt/Windows.UI.StartScreen.h>

namespace aip { namespace tile_notification {
// The caller owns its existing WinRT apartment and exception reporting policy.
inline bool DeliverWinrt(const std::wstring& transport, std::wstring& error, std::wstring* badgeError = nullptr, bool* secondaryTileMissing = nullptr)
{
    using namespace winrt::Windows::Data::Xml::Dom;
    using namespace winrt::Windows::UI::Notifications;
    using namespace winrt::Windows::UI::StartScreen;
    if (secondaryTileMissing) *secondaryTileMissing = false;
    Payload precheck;
    if (!Decode(transport, precheck, error)) return false;
    if (!precheck.options.secondaryTileId.empty()) {
        const auto tileStatics = aip::AcquireUncachedActivationFactory<SecondaryTile, ISecondaryTileStatics>();
        if (!tileStatics.Exists(winrt::hstring(precheck.options.secondaryTileId))) {
            if (secondaryTileMissing) *secondaryTileMissing = true;
            error = L"The target secondary tile is no longer pinned.";
            return false;
        }
    }
    try {
        return Deliver(transport,
            [](const std::wstring& text) {
                const auto xmlFactory = aip::AcquireUncachedActivationFactory<XmlDocument, winrt::Windows::Foundation::IActivationFactory>();
                auto xml = xmlFactory.ActivateInstance<XmlDocument>();
                xml.LoadXml(winrt::hstring(text));
                return xml;
            },
            [](const XmlDocument& xml) {
                const auto tileFactory = aip::AcquireUncachedActivationFactory<TileNotification, ITileNotificationFactory>();
                return tileFactory.CreateTileNotification(xml);
            },
            [](TileNotification& notification, const std::wstring& tag) { notification.Tag(winrt::hstring(tag)); },
            [](const std::wstring& target) {
                const auto tileManager = aip::AcquireUncachedActivationFactory<TileUpdateManager, ITileUpdateManagerStatics>();
                return target.empty() ? tileManager.CreateTileUpdaterForApplication()
                    : tileManager.CreateTileUpdaterForSecondaryTile(winrt::hstring(target));
            }, error, [](const std::wstring& target, int count) {
                const auto badgeManager = aip::AcquireUncachedActivationFactory<BadgeUpdateManager, IBadgeUpdateManagerStatics>();
                const auto updater = target.empty() ? badgeManager.CreateBadgeUpdaterForApplication() : badgeManager.CreateBadgeUpdaterForSecondaryTile(winrt::hstring(target));
                if (count == 0) { updater.Clear(); return; }
                const auto xmlFactory = aip::AcquireUncachedActivationFactory<XmlDocument, winrt::Windows::Foundation::IActivationFactory>();
                auto document = xmlFactory.ActivateInstance<XmlDocument>();
                document.LoadXml(winrt::hstring(BadgeXml(count)));
                const auto badgeFactory = aip::AcquireUncachedActivationFactory<BadgeNotification, IBadgeNotificationFactory>();
                updater.Update(badgeFactory.CreateBadgeNotification(document));
            }, badgeError);
    } catch (const winrt::hresult_error& e) {
        if (static_cast<unsigned int>(e.code().value) == 0x8000000Eu) {
            if (!precheck.options.secondaryTileId.empty()) {
                if (secondaryTileMissing) *secondaryTileMissing = true;
                error = L"The target secondary tile is no longer pinned.";
            } else {
                error = L"The primary Live Tile updater rejected the call (E_ILLEGAL_METHOD_CALL); the tile may not be pinned or the package notification channel is temporarily unavailable.";
            }
            return false;
        }
        throw;
    }
}
} }
#endif
