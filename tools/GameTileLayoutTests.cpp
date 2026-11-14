#include "../dependencies/game_tile_layout.h"
#include "../dependencies/tile_notification_payload.h"
#include <iostream>
#include <stdexcept>
static int checks=0;
static void Check(bool condition,const char* message){++checks;if(!condition)throw std::runtime_error(message);}
int main(){try{using namespace aip::content;std::wstring error;
    for(const auto* placement:{L"Right",L"Left",L"None"}){std::wstring value=placement;Check(NormalizeTextPresentationSetting(L"TextIconPlacement",value,error),"known icon positions validate");}
    for(const auto* value:{L"",L"Other",L"center"}){std::wstring copy=value;Check(!NormalizeTextPresentationSetting(L"TextIconPlacement",copy,error),"unsupported icon positions are rejected");}
    for(const auto* key:{L"TextIconScalePercent",L"TextRowSpacing"})for(const auto* value:{L"-1",L"NaN",L"1.5",L"9999"}){std::wstring copy=value;Check(!NormalizeTextPresentationSetting(key,copy,error),"layout sizes reject malformed or unsafe input");}
    std::wstring minimum=L"25",maximum=L"200",tooSmall=L"24",tooBig=L"201";Check(NormalizeTextPresentationSetting(L"TextIconScalePercent",minimum,error)&&NormalizeTextPresentationSetting(L"TextIconScalePercent",maximum,error)&&!NormalizeTextPresentationSetting(L"TextIconScalePercent",tooSmall,error)&&!NormalizeTextPresentationSetting(L"TextIconScalePercent",tooBig,error),"icon scale enforces both inclusive bounds");
    Snapshot frame;frame.gameSource=true;frame.detailRows={{L"Long & readable title",L"A wrapped resource value",L"",L"notes-genshin-resin_full"},{L"Second activity",L"Complete",L"",L""},{L"Third activity",L"0/4",L"",L""},{L"Fourth",L"4/5"},{L"Fifth",L"Ready"},{L"Sixth",L"Hidden by tile capacity"}};
    const auto original=frame.presentation;const auto p=GameTextPresentation(original);
    Check(p.wrap&&p.primaryStyle==L"base"&&p.primaryLines==3&&p.secondaryLines==2&&p.iconPlacement==L"Right"&&original.preset==L"Default","game Default follows readable Medium RSS typography without mutating source configuration");
    for(const auto size:std::vector<std::pair<int,int>>{{150,150},{310,150},{310,310}}){const auto game=GameTextPresentation(original,size.first,size.second),rss=RssRichPresentation(original,size.first,size.second);
        Check(game.primaryStyle==rss.primaryStyle&&game.secondaryStyle==rss.secondaryStyle&&game.primaryLines==rss.primaryLines&&game.secondaryLines==rss.secondaryLines&&game.wrap==rss.wrap&&game.gapLines==rss.gapLines,"default game text uses RSS's effective per-size styles and line budgets");
        Check(GameTileRows(size.first,size.second)>RssRichTileRows(size.first,size.second),"default game entries are not reduced to RSS's headline capacity");}
    Check(GameTileRows(150,150)==2&&GameTileRows(310,150)==3&&GameTileRows(310,310)==5&&GameTileRows(71,71)==0,"Default admits the compact two/three/five game resources");
    std::vector<MediaIndicatorImage> icons{{L"ms-appx:///row-icon.png",L"Resource"}};
    for(const int width:{150,310}){std::wstring xml;Check(AppendGameTileBinding(xml,width==150?L"TileMedium":L"TileWide",width,150,frame,L"",icons,L"ms-appx:///gap.png"),"game layout builds both horizontal sizes");
        Check(xml.find(L"Long &amp; readable title")!=std::wstring::npos&&xml.find(L"hint-maxLines=\"2\"")!=std::wstring::npos,"titles escape XML and support wrapping");
        Check(xml.find(L"Long &amp; readable title")<xml.find(L"ms-appx:///row-icon.png"),"default icon column follows the text column");
        Check(xml.find(L"Second activity")!=std::wstring::npos&&(xml.find(L"Third activity")!=std::wstring::npos)==(width>200)&&xml.find(L"Fourth")==std::wstring::npos,"Medium and Wide admit two and three resources");
        const auto geometry=ComputeGameRowGeometry(width,true,p);Check(geometry.iconX>geometry.textX+geometry.textWidth&&geometry.iconX+geometry.iconSide<=width-10+.001,"right icon and text have separate bounded columns");
    }
    auto left=frame;left.presentation.iconPlacement=L"Left";std::wstring xml;
    Check(AppendGameTileBinding(xml,L"TileWide",310,150,left,L"",icons)&&xml.find(L"ms-appx:///row-icon.png")<xml.find(L"Long &amp; readable title"),"Left explicitly reverses icon and text ordering");
    const auto small=ComputeGameRowGeometry(150,true,p);auto larger=p;larger.iconScalePercent=200;Check(ComputeGameRowGeometry(150,true,larger).iconSide>small.iconSide,"icon scale changes geometry without changing topic data");
    auto none=frame;none.presentation.iconPlacement=L"None";xml.clear();AppendGameTileBinding(xml,L"TileLarge",310,310,none,L"",icons);
    Check(xml.find(L"row-icon.png")==std::wstring::npos&&xml.find(L"Fifth")!=std::wstring::npos&&xml.find(L"Sixth")==std::wstring::npos,"None suppresses row icons while default Large admits five resources");
    Check(ComputeGameRowGeometry(150,false,p).textWidth==130&&ComputeGameRowGeometry(150,true,none.presentation).textWidth==130,"unavailable and disabled icons return the full width to text");
    xml.clear();AppendGameTileBinding(xml,L"TileWide",310,150,frame,L"",{});Check(xml.find(L"alt=")==std::wstring::npos&&xml.find(L"A wrapped resource value")!=std::wstring::npos,"missing WuWa artwork keeps ordinary readable text without a fabricated icon");
    auto custom=frame;custom.presentation.preset=L"Custom";custom.presentation.primaryStyle=L"title";custom.presentation.primaryLines=1;custom.presentation.wrap=false;custom.presentation.align=L"right";custom.presentation.rowSpacing=0;
    xml.clear();AppendGameTileBinding(xml,L"TileWide",310,150,custom,L"",icons,L"ms-appx:///gap.png");Check(xml.find(L"hint-style=\"title\"")!=std::wstring::npos&&xml.find(L"hint-wrap=\"false\"")!=std::wstring::npos&&xml.find(L"hint-align=\"right\"")!=std::wstring::npos&&xml.find(L"gap.png")==std::wstring::npos,"explicit typography and zero row spacing remain effective");
    Check(GameTileRows(150,150,custom.presentation)==2&&GameTileRows(310,150,custom.presentation)==3&&GameTileRows(310,310,custom.presentation)==5,"Custom retains its explicit compact capacity instead of being remapped to Default RSS capacity");
    auto controls=original;controls.iconPlacement=L"Left";controls.iconScalePercent=175;controls.rowSpacing=21;
    const auto retained=GameTextPresentation(controls,310,150);Check(retained.iconPlacement==L"Left"&&retained.iconScalePercent==175&&retained.rowSpacing==21,"RSS default typography preserves independent game icon and row-spacing controls");
    auto stale=frame;stale.detailRows.insert(stale.detailRows.begin(),{L"",L"Refreshed 5m ago\nRefresh delayed",L""});
    for(const auto size:std::vector<std::pair<int,int>>{{150,150},{310,150},{310,310}}){const auto count=GameVisibleRowCount(stale,size.first,size.second);
        Check(count==GameTileRows(size.first,size.second)+1,"one leading freshness status does not consume the resource-entry budget");
        const auto style=GameTextPresentation(stale.presentation,size.first,size.second);Check(GameRowPresentation(stale,style,0,size.first,size.second).secondaryLines>=2,"freshness age and threshold error retain a two-line status budget");
        Check(GameRowPresentation(stale,style,1,size.first,size.second).primaryLines==(size.first>200&&size.second<=200?1:style.primaryLines),"Wide resources reserve room for the freshness header without shrinking the resource entry capacity");
        std::wstring statusXml;AppendGameTileBinding(statusXml,size.first==150?L"TileMedium":size.second==150?L"TileWide":L"TileLarge",size.first,size.second,stale,L"");
        Check(statusXml.find(L"Refreshed 5m ago")!=std::wstring::npos&&statusXml.find(L"Long &amp; readable title")!=std::wstring::npos,"stale native XML retains useful resource information alongside its age");}
    stale.presentation=custom.presentation;Check(GameVisibleRowCount(stale,150,150)==2,"Custom retains the old total-row capacity even with a status row");
    Check(GameEffectiveRowSpacing(frame,310,310)==2&&GameEffectiveRowSpacing(frame,310,150)==frame.presentation.rowSpacing&&GameEffectiveRowSpacing(frame,150,150)==frame.presentation.rowSpacing,"Default tightens only the Large gap that would otherwise cost the fifth resource");
    auto four=frame;four.detailRows.resize(4);Check(GameEffectiveRowSpacing(four,310,310)==four.presentation.rowSpacing,"four Large rows keep the configured gap");
    auto customGap=custom;customGap.presentation.rowSpacing=9;Check(GameEffectiveRowSpacing(customGap,310,310)==9,"Custom keeps its exact row spacing at every size");
    auto tight=frame;tight.presentation.rowSpacing=0;Check(GameEffectiveRowSpacing(tight,310,310)==0,"a smaller configured gap is never widened");
    auto changed=frame.presentation;changed.rowSpacing=24;Check(TextPresentationKey(changed)!=TextPresentationKey(frame.presentation),"row spacing participates in render invalidation");changed=frame.presentation;changed.iconPlacement=L"None";Check(TextPresentationKey(changed)!=TextPresentationKey(frame.presentation),"icon position participates in render invalidation");
    xml=L"sentinel";Check(!AppendGameTileBinding(xml,L"TileSmall",71,71,frame,L"")&&xml==L"sentinel","Small remains static instead of acquiring unreadable game text");
    // Payload economy. Default restates none of Windows' defaults; presets that name a value keep it.
    xml.clear();AppendGameTileBinding(xml,L"TileLarge",310,310,frame,L"",icons,L"ms-appx:///gap.png");
    Check(xml.find(L"<binding template=\"TileLarge\">")==0&&xml.find(L"hint-align=")==std::wstring::npos&&xml.find(L"hint-textStacking=\"top\"")==std::wstring::npos&&
        xml.find(L"hint-textStacking=\"center\"")!=std::wstring::npos&&xml.find(L" alt=\"Resource\"")!=std::wstring::npos&&xml.find(L"gap.png")!=std::wstring::npos,
        "Default leaves top stacking and reading-direction alignment to Windows while keeping the centred artwork column, its alternate text and the row gaps");
    auto named=frame;named.presentation.preset=L"Custom";named.presentation.stacking=L"bottom";xml.clear();AppendGameTileBinding(xml,L"TileWide",310,150,named,L"",icons);
    Check(xml.find(L"<binding template=\"TileWide\" hint-textStacking=\"bottom\">")==0&&xml.find(L"hint-align=\"left\"")!=std::wstring::npos,"Custom keeps the stacking and the alignment it names, including left");
    auto headlines=frame;headlines.presentation.preset=L"RssHeadlines";xml.clear();AppendGameTileBinding(xml,L"TileWide",310,150,headlines,L"",icons);
    Check(xml.find(L"hint-align=\"left\"")!=std::wstring::npos,"an explicitly chosen RssHeadlines preset keeps its alignment too");
    // What a binding gives up when the whole notification would not fit, cheapest first.
    const auto unlimited=static_cast<std::size_t>(-1);GameBindingTrim trim;
    Check(trim.iconAlt&&trim.rowGaps&&trim.rowCap==unlimited&&GameVisibleRowCount(frame,310,310,trim.rowCap)==5,"an untrimmed binding is the full layout");
    Check(NextGameBindingTrim(trim)&&!trim.iconAlt&&trim.rowGaps&&trim.rowCap==unlimited,"alternate text is given up first");
    xml.clear();AppendGameTileBinding(xml,L"TileLarge",310,310,frame,L"",icons,L"ms-appx:///gap.png",trim);
    Check(xml.find(L" alt=")==std::wstring::npos&&xml.find(L"row-icon.png")!=std::wstring::npos&&xml.find(L"gap.png")!=std::wstring::npos&&xml.find(L"Fifth")!=std::wstring::npos,
        "dropping alternate text keeps the artwork, the gaps and every resource");
    Check(NextGameBindingTrim(trim)&&!trim.rowGaps&&trim.rowCap==unlimited,"row gaps are given up second");
    xml.clear();AppendGameTileBinding(xml,L"TileLarge",310,310,frame,L"",icons,L"ms-appx:///gap.png",trim);
    Check(xml.find(L"gap.png")==std::wstring::npos&&xml.find(L"row-icon.png")!=std::wstring::npos&&xml.find(L"Fifth")!=std::wstring::npos,"dropping gaps still keeps every resource");
    Check(NextGameBindingTrim(trim)&&trim.rowCap==4,"resources are given up last, starting with the largest size");
    xml.clear();AppendGameTileBinding(xml,L"TileLarge",310,310,frame,L"",icons,L"ms-appx:///gap.png",trim);
    Check(xml.find(L"Fourth")!=std::wstring::npos&&xml.find(L"Fifth")==std::wstring::npos,"a row cap removes only the last Large resource");
    xml.clear();AppendGameTileBinding(xml,L"TileWide",310,150,frame,L"",icons,L"ms-appx:///gap.png",trim);
    Check(xml.find(L"Third activity")!=std::wstring::npos,"smaller sizes are untouched until the cap reaches them");
    Check(GameEffectiveRowSpacing(frame,310,310,4)==frame.presentation.rowSpacing&&GameEffectiveRowSpacing(frame,310,310,unlimited)==2,"a Large tile capped below five rows returns to the configured gap");
    auto capped=frame;capped.detailRows.insert(capped.detailRows.begin(),{L"",L"Refreshed 5m ago\nRefresh delayed",L""});
    Check(GameVisibleRowCount(capped,310,310,2)==3&&GameVisibleRowCount(capped,150,150,1)==2,"a row cap counts resources and keeps the freshness header");
    std::size_t steps=0;while(NextGameBindingTrim(trim))++steps;Check(steps==3&&trim.rowCap==1&&!NextGameBindingTrim(trim),"the ladder ends at one resource per size and then stops");
    // The whole notification, as the host assembles it: wrapper plus Medium, Wide and Large.
    const auto payload=[](const Snapshot& source,const GameBindingTrim& with){std::vector<MediaIndicatorImage> art;
        for(const auto& row:source.detailRows)art.push_back({row.iconTopic.empty()?std::wstring{}:L"ms-appx:///Assets/NotesRows/v1/"+row.iconTopic+L".png",row.primary});
        std::wstring text=L"<tile>\r\n  <visual branding=\"nameAndLogo\" arguments=\"--ini &quot;C:\\Users\\Example\\AppData\\Local\\Programs\\Scripts\\Projects\\DesktopStub\\build\\DesktopStub.ini&quot; --tile-setup genshin-0123456789abcdef\">\r\n";
        const int widths[]={150,310,310},heights[]={150,150,310};const wchar_t* names[]={L"TileMedium",L"TileWide",L"TileLarge"};
        for(int size=0;size<3;++size)AppendGameTileBinding(text,names[size],widths[size],heights[size],source,L"",art,with.rowGaps?L"ms-appx:///Assets/GameRows/v1/Gap-"+std::to_wstring(widths[size]-20)+L"x"+
            std::to_wstring(GameEffectiveRowSpacing(source,widths[size],heights[size],with.rowCap))+L".png":std::wstring{},with);
        return text+L"  </visual>\r\n</tile>";};
    const auto fitted=[&](const Snapshot& source,GameBindingTrim& with){auto text=payload(source,with);
        while(aip::tile_notification::XmlUtf8Bytes(text)>aip::tile_notification::PlatformXmlUtf8Bytes&&NextGameBindingTrim(with))text=payload(source,with);return text;};
    const auto within=[](const std::wstring& text){return aip::tile_notification::XmlUtf8Bytes(text)<=aip::tile_notification::PlatformXmlUtf8Bytes;};
    Snapshot genshin;genshin.gameSource=true;genshin.detailRows={{L"Resin 200/200",L"Full",L"",L"notes-genshin-resin_full"},{L"Commissions",L"0/4",L"",L"notes-genshin-commission"},
        {L"Expeditions ready",L"5/5",L"",L"notes-genshin-expedition"},{L"Realm",L"2000/2000",L"",L"notes-genshin-realm"},{L"Weekly Bosses",L"3/3",L"",L"notes-genshin-weekly_boss"}};
    GameBindingTrim untouched;const auto reported=fitted(genshin,untouched);
    Check(within(reported)&&untouched.iconAlt&&untouched.rowGaps&&untouched.rowCap==unlimited&&reported.find(L"Weekly Bosses")!=std::wstring::npos&&reported.find(L"Gap-290x2.png")!=std::wstring::npos,
        "the ten illustrated rows of a full Genshin tile fit Windows' payload limit without giving anything up");
    auto delayed=genshin;delayed.detailRows.insert(delayed.detailRows.begin(),{L"",L"Refreshed 2h ago\nRefresh delayed: the account service rejected this request (code -3). The saved login was kept; retry or check the account settings.",L""});
    GameBindingTrim eased;const auto delayedXml=fitted(delayed,eased);
    Check(!within(payload(delayed,GameBindingTrim{}))&&within(delayedXml)&&!eased.iconAlt&&delayedXml.find(L"Refresh delayed")!=std::wstring::npos&&delayedXml.find(L"Resin 200/200")!=std::wstring::npos,
        "a long freshness header that would overflow is paid for with alternate text and gaps before resources");
    Snapshot verbose;verbose.gameSource=true;for(int row=0;row<6;++row)verbose.detailRows.push_back({std::wstring(120,static_cast<wchar_t>(L'A'+row)),std::wstring(120,static_cast<wchar_t>(L'a'+row)),L"",L"notes-genshin-resin_full"});
    GameBindingTrim hard;const auto verboseXml=fitted(verbose,hard);
    Check(within(verboseXml)&&hard.rowCap>=1&&hard.rowCap<5&&verboseXml.find(std::wstring(120,L'A'))!=std::wstring::npos&&verboseXml.find(L"<binding template=\"TileLarge\">")!=std::wstring::npos,
        "rows that cannot all fit are capped until the payload does, and every size keeps its first resource");
    std::cout<<checks<<" game layout checks passed\n";return 0;
}catch(const std::exception& error){std::cerr<<"FAIL "<<error.what()<<'\n';return 1;}}
