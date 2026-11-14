// All four actual typed game routes, shared native binding and bitmap layout.
// Accounts stay blank and transports are inert; sample resources are injected.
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
        // Windows draws an empty tile for a notification above its payload
        // limit, so the real builder is measured with all three sizes at once.
        const auto directory=aip::GetDirectoryName(g_iniPath)+L"\\GamePayloadBudget";const bool created=CreateDirectoryW(directory.c_str(),nullptr)!=FALSE;
        Check(created,"payload budget fixture owns a new private asset directory");
        const auto oldTemplate=g_liveTileTemplateStyle.load(),oldTarget=g_manifestCompatibilityTarget.load();
        g_liveTileTemplateStyle=static_cast<int>(LiveTileTemplateStyle::Adaptive);g_manifestCompatibilityTarget=static_cast<int>(ManifestCompatibilityTarget::Windows10);
        Snapshot full;full.active=true;full.gameSource=true;full.backgroundId=BackgroundId::Transparent;full.policy.included=false;
        full.secondaryTileId=L"AipSource_genshin-0123456789abcdef";
        full.activationArguments=L"--ini \"C:\\Users\\Example\\AppData\\Local\\Programs\\Scripts\\Projects\\DesktopStub\\build\\DesktopStub.ini\" --tile-setup genshin-0123456789abcdef";
        full.detailRows={{L"Resin 200/200",L"Full",L"",L"notes-genshin-resin_full"},{L"Commissions",L"0/4",L"",L"notes-genshin-commission"},
            {L"Expeditions ready",L"5/5",L"",L"notes-genshin-expedition"},{L"Realm",L"2000/2000",L"",L"notes-genshin-realm"},{L"Weekly Bosses",L"3/3",L"",L"notes-genshin-weekly_boss"}};
        const std::vector<LiveTileUpdateAsset> assets{{L"LiveMediumTile",L"absent.png",L"TileMedium",L"absent-game-budget.png",150,150},
            {L"LiveWideTile",L"absent.png",L"TileWide",L"absent-game-budget.png",310,150},{L"LiveLargeTile",L"absent.png",L"TileLarge",L"absent-game-budget.png",310,310}};
        const auto published=[&](Snapshot& frame){ContentRenderScope scope(&frame);aip::tile_notification::Payload payload;std::wstring decodeError;
            const auto transport=BuildLiveTileXml(directory,ManifestDisplayInfo{},assets);
            Check(!transport.empty()&&aip::tile_notification::Decode(transport,payload,decodeError)&&payload.options.secondaryTileId==frame.secondaryTileId,
                "a game notification is built for its secondary tile and decodes through the private transport");return payload.xml;};
        const auto within=[](const std::wstring& text){return aip::tile_notification::XmlUtf8Bytes(text)<=aip::tile_notification::PlatformXmlUtf8Bytes;};
        if(created){
            const auto xml=published(full);
            Check(within(xml)&&xml.find(L">Weekly Bosses</text>")!=std::wstring::npos&&xml.find(L" alt=\"Resin 200/200\"")!=std::wstring::npos&&
                xml.find(L"Assets/GameRows/v1/Gap-290x2.png")!=std::wstring::npos&&xml.find(L"--tile-setup genshin-0123456789abcdef")!=std::wstring::npos,
                "a full illustrated Genshin notification, all three sizes with its activation arguments, stays within Windows' payload limit untrimmed");
            auto delayed=full;delayed.detailRows.insert(delayed.detailRows.begin(),{L"",L"Refreshed 2h ago\nRefresh delayed: the account service rejected this request (code -3). The saved login was kept; retry or check the account settings.",L""});
            const auto delayedXml=published(delayed);
            Check(within(delayedXml)&&delayedXml.find(L" alt=")==std::wstring::npos&&delayedXml.find(L"Refresh delayed")!=std::wstring::npos&&
                delayedXml.find(L">Resin 200/200</text>")!=std::wstring::npos&&delayedXml.find(L">Realm</text>")!=std::wstring::npos,
                "an overflowing freshness header is paid for with alternate text and gaps before resources in the real publication path");
            auto verbose=full;verbose.detailRows.clear();
            for(int row=0;row<6;++row)verbose.detailRows.push_back({std::wstring(120,static_cast<wchar_t>(L'A'+row)),std::wstring(120,static_cast<wchar_t>(L'a'+row)),L"",L"notes-genshin-resin_full"});
            const auto verboseXml=published(verbose);
            Check(within(verboseXml)&&verboseXml.find(std::wstring(120,L'A'))!=std::wstring::npos&&verboseXml.find(std::wstring(120,L'E'))==std::wstring::npos&&
                verboseXml.find(L"<binding template=\"TileLarge\">")!=std::wstring::npos,
                "rows that cannot all fit are capped until the notification does, and every size still publishes");
            std::cout<<"Game notification bytes: full="<<aip::tile_notification::XmlUtf8Bytes(xml)<<"; delayed="<<aip::tile_notification::XmlUtf8Bytes(delayedXml)<<
                "; verbose="<<aip::tile_notification::XmlUtf8Bytes(verboseXml)<<"; limit="<<aip::tile_notification::PlatformXmlUtf8Bytes<<"\n";
            for(const auto* topic:{L"notes-genshin-resin_full",L"notes-genshin-commission",L"notes-genshin-expedition",L"notes-genshin-realm",L"notes-genshin-weekly_boss"})
                DeleteFileW((directory+L"\\Assets\\NotesRows\\v1\\"+topic+L".png").c_str());
            for(const auto* gap:{L"Gap-130x6.png",L"Gap-290x6.png",L"Gap-290x2.png"})DeleteFileW((directory+L"\\Assets\\GameRows\\v1\\"+gap).c_str());
            for(const auto* relative:{L"\\Assets\\NotesRows\\v1",L"\\Assets\\NotesRows",L"\\Assets\\GameRows\\v1",L"\\Assets\\GameRows",L"\\Assets"})RemoveDirectoryW((directory+relative).c_str());
            Check(RemoveDirectoryW(directory.c_str())!=FALSE,"payload budget fixture removes only its private generated files and directories");
        }
        g_liveTileTemplateStyle=oldTemplate;g_manifestCompatibilityTarget=oldTarget;
    }
    g_notificationsEnabled=notifications;
}
