// All four actual typed game routes, shared native binding and bitmap layout.
// Accounts stay blank and transports are inert; sample resources are injected.
#include "../../tools/fixtures/GenshinTilePayload.h"
static void TestGameRssParityHost(){
    using namespace aip::content;std::wstring error;
    const auto document=aip::ParseIniDocument(L"[Tiles]\r\nInstances=genshin,hsr,zzz,wuwa\r\n[Tile.genshin]\r\nType=Genshin\r\n[Tile.hsr]\r\nType=HSR\r\n[Tile.zzz]\r\nType=ZZZ\r\n[Tile.wuwa]\r\nType=WuWa\r\n");
    TileInstanceConfiguration cfg;Check(ReadTileInstanceConfiguration([&](const wchar_t* section,const wchar_t* key,const wchar_t* fallback){std::wstring value;
        return aip::ReadIniValueFromDoc(document,section,key,value)?value:std::wstring(fallback);},cfg,error)&&cfg.tiles.size()==4,"all four game types parse with independent default presentation and no account data");
    const auto notifications=g_notificationsEnabled.load();g_notificationsEnabled=false;
    ScopedGdiPlus gdi;Check(gdi.ok(),"game parity bitmap fixture uses offscreen GDI only");
    for(const auto& tile:cfg.tiles){TileInstanceProviderState provider;const auto routed=ComposeTileInstance(tile,provider,SmtcMediaSnapshot{},false,false);provider.Stop();
        Check(routed.gameSource&&!routed.prayerSource&&!routed.smtcSource,"Genshin HSR ZZZ and WuWa each route through the common game renderer");
        auto frame=routed;frame.detailRows={{L"First resource",L"120/240",L""},{L"Second resource",L"4/5",L""},{L"Third resource",L"Ready",L""},{L"Fourth resource",L"3/3",L""},{L"Fifth resource",L"Done",L""},{L"Sixth resource",L"Hidden",L""}};
        if(tile.type!=TileInstanceType::Wuwa)frame.detailRows[0].iconTopic=aip::notes::ResourceRowIcon(static_cast<aip::notes::ResourceKind>(DescribeTileInstanceType(tile.type).notesResource),aip::notes::StateKind::Ok);
        for(const auto size:std::vector<std::pair<int,int>>{{150,150},{310,150},{310,310}}){
            const auto effective=GameTextPresentation(frame.presentation,size.first,size.second),rss=RssRichPresentation(TextPresentation{},size.first,size.second);
            Check(effective.primaryStyle==rss.primaryStyle&&effective.primaryLines==rss.primaryLines&&effective.secondaryLines==rss.secondaryLines,"every typed game shares RSS's effective per-size text budget");
            const auto limit=GameTileRows(size.first,size.second,frame.presentation);std::wstring xml;
            Check(limit==(size.second>200?5u:size.first>200?3u:2u)&&limit>RssRichTileRows(size.first,size.second),"every typed game admits the compact two/three/five resources instead of RSS's headline capacity");
            const auto admitted=[&](const std::wstring& text){return text.find(L"Second resource")!=std::wstring::npos&&(text.find(L"Third resource")!=std::wstring::npos)==(limit>=3)&&
                (text.find(L"Fourth resource")!=std::wstring::npos)==(limit>=4)&&(text.find(L"Fifth resource")!=std::wstring::npos)==(limit>=5)&&text.find(L"Sixth resource")==std::wstring::npos;};
            const std::vector<MediaIndicatorImage> icons=tile.type==TileInstanceType::Wuwa?std::vector<MediaIndicatorImage>{}:std::vector<MediaIndicatorImage>{{L"ms-appx:///fixture-resource.png",L"Resource"}};
            Check(AppendGameTileBinding(xml,size.first==150?L"TileMedium":size.second==150?L"TileWide":L"TileLarge",size.first,size.second,frame,L"",icons)&&
                admitted(xml),"each game's native XML uses the compact game capacity at all sizes");
            Check(icons.empty()?xml.find(L"<image")==std::wstring::npos:xml.find(L"First resource")<xml.find(L"fixture-resource.png"),"available game artwork follows text; WuWa keeps full-width text without fabricated artwork");
            const auto visible=TileSnapshotVisibleText(frame,size.second,TileStatusLabels{},size.first);
            Check(admitted(visible),"contents adapter uses the same game resource capacity as native XML");
            if(gdi.ok()){Gdiplus::Bitmap bitmap(size.first,size.second,PixelFormat32bppARGB);bool rendered=false;
                {Gdiplus::Graphics graphics(&bitmap);graphics.Clear(Gdiplus::Color(0,0,0,0));rendered=RenderGameRowsSimulation(graphics,frame,size.first,size.second,1.0);}
                Check(rendered,"all four game default layouts render through the real bitmap path");
                bool ink=false;for(int y=8;y<100&&!ink;y+=2)for(int x=8;x<size.first-8;x+=2){Gdiplus::Color pixel;bitmap.GetPixel(x,y,&pixel);if(pixel.GetA()){ink=true;break;}}
                Check(ink,"game bitmap contains visible resource text");}
        }
        auto stale=frame;stale.detailRows.insert(stale.detailRows.begin(),{L"",L"Refreshed 5m ago\nRefresh delayed",L""});
        Check(GameVisibleRowCount(stale,150,150)==3&&TileSnapshotVisibleText(stale,150,TileStatusLabels{},150).find(L"Second resource")!=std::wstring::npos,"Medium freshness metadata keeps both game resources admitted");
        Check(GameEffectiveRowSpacing(frame,310,310)==2&&GameEffectiveRowSpacing(frame,310,150)==frame.presentation.rowSpacing,"Default tightens only the Large gap that would otherwise cost the fifth resource");
    }
    {
        Snapshot fallback;fallback.active=true;fallback.gameSource=true;fallback.wrapSourceText=true;fallback.backgroundId=BackgroundId::Transparent;
        fallback.text={L"Game setup",L"Choose an account",L""};fallback.presentation.preset=L"Custom";
        fallback.presentation.primaryStyle=L"subtitle";fallback.presentation.secondaryStyle=L"captionSubtle";
        fallback.policy.included=true;fallback.policy.values[L"settings.livetiletemplatestyle"]=L"Adaptive";
        std::vector<LiveTileUpdateAsset> assets={{L"Medium",L"MediumTile.png",L"TileMedium",L"MediumTile.png",150,150}};
        ContentRenderScope scope(&fallback);const auto xml=BuildLiveTileXml(GetExeDir(),CurrentManifestDisplayInfo(),assets);
        Check(xml.find(L"hint-style=\"subtitle\"")!=std::wstring::npos&&xml.find(L"Game setup")!=std::wstring::npos,
            "game setup/error fallback preserves explicit Custom style in the actual native publication path");
    }
    {
        // Compatibility.PayloadLimit through the real publication path, with the
        // rows, branding and path length of the Genshin notification Windows
        // stored on November 15. Disabled must reproduce it byte for byte.
        namespace limit=aip::tile_payload;
        const auto directory=aip::GetDirectoryName(g_iniPath)+L"\\GamePayloadLimit";const bool created=CreateDirectoryW(directory.c_str(),nullptr)!=FALSE;
        Check(created,"payload limit fixture owns a new private asset directory");
        std::wstring original;Check(ReadIniFileForMutation(original),"payload limit fixture reads the private profile it will restore");
        const auto withGlobal=[&](const wchar_t* value){auto text=original;
            return aip::WriteIniValueToText(text,L"Settings",L"LiveTilePayloadLimit",value)&&WriteContentFixture(text);};
        const auto oldTemplate=g_liveTileTemplateStyle.load(),oldTarget=g_manifestCompatibilityTarget.load();
        g_liveTileTemplateStyle=static_cast<int>(LiveTileTemplateStyle::Adaptive);g_manifestCompatibilityTarget=static_cast<int>(ManifestCompatibilityTarget::Windows10);
        Snapshot full;full.active=true;full.gameSource=true;full.name=L"Genshin";full.backgroundId=BackgroundId::Transparent;full.secondaryBranding=L"NameAndLogo";
        full.secondaryTileId=L"AipSource_genshin-0123456789abcdef";
        full.activationArguments=L"--ini \"C:\\Users\\Example\\AppData\\Local\\Programs\\Scripts\\Projects\\DesktopStub\\build\\DesktopStub.ini\" --tile-setup genshin-0123456789abcdef";
        full.detailRows={{L"Resin 200/200",L"Full",L"",L"notes-genshin-resin_full"},{L"Commissions",L"0/4",L"",L"notes-genshin-commission"},
            {L"Expeditions ready",L"5/5",L"",L"notes-genshin-expedition"},{L"Realm",L"2000/2000",L"",L"notes-genshin-realm"},{L"Weekly Bosses",L"3/3",L"",L"notes-genshin-weekly_boss"}};
        const std::vector<LiveTileUpdateAsset> assets{{L"LiveMediumTile",L"absent.png",L"TileMedium",L"absent-payload-limit.png",150,150},
            {L"LiveWideTile",L"absent.png",L"TileWide",L"absent-payload-limit.png",310,150},{L"LiveLargeTile",L"absent.png",L"TileLarge",L"absent-payload-limit.png",310,310}};
        const auto published=[&](const Snapshot& frame){ContentRenderScope scope(&frame);aip::tile_notification::Payload payload;std::wstring decodeError;
            const auto transport=BuildLiveTileXml(directory,ManifestDisplayInfo{},assets);
            Check(!transport.empty()&&aip::tile_notification::Decode(transport,payload,decodeError)&&payload.options.secondaryTileId==frame.secondaryTileId,
                "a game notification is built for its secondary tile and decodes through the private transport");return payload.xml;};
        const auto own=[](Snapshot frame,const wchar_t* value){frame.policy.included=true;frame.policy.values[L"settings.livetilepayloadlimit"]=value;return frame;};
        const std::vector<std::wstring> gaps{L"ms-appx:///Assets/GameRows/v1/Gap-130x6.png",L"ms-appx:///Assets/GameRows/v1/Gap-290x6.png",L"ms-appx:///Assets/GameRows/v1/Gap-290x2.png"};
        const auto logged=[](const std::wstring& text){std::lock_guard<std::mutex> lock(g_logMutex);
            for(const auto& line:g_logBuf.Snapshot())if(line.find(text)!=std::wstring::npos)return true;return false;};
        if(created&&withGlobal(L"Disabled")){
            const auto today=published(full);
            Check(today==GenshinFiveRowTileXml&&limit::XmlUtf8Bytes(today)==GenshinFiveRowTileXmlBytes,
                "with the limit Disabled the five-row Genshin notification equals the one Windows stored, byte for byte");
            Check(published(own(full,L"Disabled"))==today,"a tile's own Disabled limit leaves its notification unchanged too");
            limit::FitReport expected;const auto expectedXml=limit::FitTileXml(GenshinFiveRowTileXml,limit::Limit5KB,gaps,expected);
            const auto fitted=published(own(full,L"5KB"));
            Check(fitted==expectedXml&&limit::XmlUtf8Bytes(fitted)<=5000u&&fitted.find(L">Weekly Bosses</text>")!=std::wstring::npos&&
                fitted.find(L" alt=")==std::wstring::npos&&fitted.find(L"GameRows/v1/Gap-")==std::wstring::npos&&fitted.find(L"--tile-setup genshin-0123456789abcdef")!=std::wstring::npos,
                "with settings.livetilepayloadlimit=5KB the five-row frame is at most 5,000 bytes and keeps every row, giving up alternate text and row gaps");
            Check(logged(L"[i] Live Tile payload for \"Genshin\" reduced from 5520 to "+std::to_wstring(limit::XmlUtf8Bytes(fitted))+
                L" bytes for the 5000-byte limit: 10 image descriptions removed; 7 spacers removed."),"the log names the tile, both sizes and what was given up");
            const auto stateKey=[&]{ContentRenderScope scope(&full);return BuildGenerationStateKey(L"");};
            const auto defaultKey=stateKey();
            Check(withGlobal(L"5KB")&&published(full)==fitted,"[Settings] LiveTilePayloadLimit=5KB fits a frame that has no policy of its own");
            Check(published(own(full,L"Disabled"))==today,"a tile's own Disabled limit wins over the global 5KB");
            const auto limitedKey=stateKey();
            auto absent=original;aip::RemoveIniValueFromText(absent,L"Settings",L"LiveTilePayloadLimit");
            Check(WriteContentFixture(absent)&&limitedKey!=defaultKey&&stateKey()==defaultKey,
                "turning the global limit on changes the generation state, so the tile republishes, while Disabled keys it exactly as a profile without the setting");
            Check(TileDeliveryPolicyKey(own(full,L"Disabled").policy)!=TileDeliveryPolicyKey(own(full,L"5KB").policy),"a tile's own limit is part of its policy key, so toggling it republishes");
            auto delayed=own(full,L"5KB");delayed.detailRows.insert(delayed.detailRows.begin(),{L"",L"Refreshed 2h ago\nRefresh delayed: the account service rejected this request (code -3). The saved login was kept; retry or check the account settings.",L""});
            const auto delayedXml=published(delayed);
            Check(limit::XmlUtf8Bytes(delayedXml)<=5000u&&delayedXml.find(L"Refresh delayed")!=std::wstring::npos&&delayedXml.find(L">Resin 200/200</text>")!=std::wstring::npos,
                "a freshness header over a full frame still fits 5KB and keeps the header and first row");
            auto verbose=own(full,L"5KB");verbose.detailRows.clear();
            for(int row=0;row<6;++row)verbose.detailRows.push_back({std::wstring(120,static_cast<wchar_t>(L'A'+row)),std::wstring(120,static_cast<wchar_t>(L'a'+row)),L"",L"notes-genshin-resin_full"});
            const auto verboseXml=published(verbose);
            Check(limit::XmlUtf8Bytes(verboseXml)<=5000u&&verboseXml.find(L"<binding template=\"TileLarge\"")!=std::wstring::npos&&
                verboseXml.find(L"<binding template=\"TileMedium\"")!=std::wstring::npos&&verboseXml.find(L"\u2026</text>")!=std::wstring::npos,
                "long rows are shortened, then trimmed, until the notification fits, and every size still publishes");
            auto unfit=own(full,L"5KB");unfit.activationArguments+=L" --note "+std::wstring(6000,L'x');
            const auto unfitXml=published(unfit);
            Check(limit::XmlUtf8Bytes(unfitXml)>5000u&&unfitXml.find(std::wstring(6000,L'x'))!=std::wstring::npos&&unfitXml.find(L"<binding ")!=std::wstring::npos,
                "a notification whose activation link alone passes the limit is still published, smallest first, and only warned about");
            Check(logged(L"[!] Live Tile payload for \"Genshin\" is still "+std::to_wstring(limit::XmlUtf8Bytes(unfitXml))+
                L" bytes, over the 5KB payload limit of 5000 bytes. Windows may draw an empty tile."),"a payload that cannot fit is named in the log with a warning");
            std::cout<<"Genshin notification bytes: Disabled="<<limit::XmlUtf8Bytes(today)<<"; 5KB="<<limit::XmlUtf8Bytes(fitted)<<"; delayed="<<limit::XmlUtf8Bytes(delayedXml)<<
                "; verbose="<<limit::XmlUtf8Bytes(verboseXml)<<"; unfit="<<limit::XmlUtf8Bytes(unfitXml)<<"\n";
        }
        for(const auto* topic:{L"notes-genshin-resin_full",L"notes-genshin-commission",L"notes-genshin-expedition",L"notes-genshin-realm",L"notes-genshin-weekly_boss"})
            DeleteFileW((directory+L"\\Assets\\NotesRows\\v1\\"+topic+L".png").c_str());
        for(const auto* gap:{L"Gap-130x6.png",L"Gap-290x6.png",L"Gap-290x2.png"})DeleteFileW((directory+L"\\Assets\\GameRows\\v1\\"+gap).c_str());
        for(const auto* relative:{L"\\Assets\\NotesRows\\v1",L"\\Assets\\NotesRows",L"\\Assets\\GameRows\\v1",L"\\Assets\\GameRows",L"\\Assets"})RemoveDirectoryW((directory+relative).c_str());
        Check(!created||RemoveDirectoryW(directory.c_str())!=FALSE,"payload limit fixture removes only its private generated files and directories");
        Check(WriteContentFixture(original),"payload limit fixture restores the private profile");
        g_liveTileTemplateStyle=oldTemplate;g_manifestCompatibilityTarget=oldTarget;
    }
    g_notificationsEnabled=notifications;
}
