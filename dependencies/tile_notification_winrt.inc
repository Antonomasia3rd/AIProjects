#ifndef AIP_TILE_NOTIFICATION_WINRT_INC
#define AIP_TILE_NOTIFICATION_WINRT_INC
#include "tile_notification_payload.h"
#include "winrt_activation.h"
#include <winrt/Windows.Data.Xml.Dom.h>
#include <winrt/Windows.UI.Notifications.h>

namespace aip { namespace tile_notification {
// The caller owns its existing WinRT apartment and exception reporting policy.
inline bool DeliverWinrt(const std::wstring& transport, std::wstring& error,std::wstring* badgeError=nullptr)
{
    using namespace winrt::Windows::Data::Xml::Dom;
    using namespace winrt::Windows::UI::Notifications;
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
        }, error,[](const std::wstring& target,int count){
            const auto badgeManager = aip::AcquireUncachedActivationFactory<BadgeUpdateManager, IBadgeUpdateManagerStatics>();
            const auto updater=target.empty()?badgeManager.CreateBadgeUpdaterForApplication():badgeManager.CreateBadgeUpdaterForSecondaryTile(winrt::hstring(target));
            if(count==0){updater.Clear();return;}
            const auto xmlFactory = aip::AcquireUncachedActivationFactory<XmlDocument, winrt::Windows::Foundation::IActivationFactory>();
            auto document = xmlFactory.ActivateInstance<XmlDocument>();
            document.LoadXml(winrt::hstring(BadgeXml(count)));
            const auto badgeFactory = aip::AcquireUncachedActivationFactory<BadgeNotification, IBadgeNotificationFactory>();
            updater.Update(badgeFactory.CreateBadgeNotification(document));
        },badgeError);
}
} }
#endif
