#pragma once
// Pure presentation of already-fetched game notes. No provider or asset I/O.
#include "media_tile_layout.h"
#include "rss_tile_layout.h"
#include <cmath>
namespace aip { namespace content {
inline bool GameUsesRssLayout(const TextPresentation& supplied){return RssUsesRichLayout(supplied);}
// Default borrows RSS's readable typography, not its headline budget. A game
// snapshot is a list of short label/value pairs, so every preset admits the
// compact two/three/five resources. Windows omits a whole row group that
// cannot fit, and the bitmap path measures and prunes the same way.
inline std::size_t GameTileRows(int width,int height,const TextPresentation& =TextPresentation{}){
    return height<150?0u:height>200?5u:width>200?3u:2u;
}
inline TextPresentation GameTextPresentation(const TextPresentation& supplied,int width=150,int height=150){auto value=supplied;
    if(GameUsesRssLayout(supplied)){
        value=RssRichPresentation(supplied,width,height);
        // Artwork and inter-row spacing are independent game controls. Default
        // typography follows RSS without discarding these explicit choices.
        value.iconPlacement=supplied.iconPlacement;value.iconScalePercent=supplied.iconScalePercent;value.rowSpacing=supplied.rowSpacing;
    }
    return value;
}
// A leading status-only row (for example the last refresh age) is presentation
// metadata, not a resource entry. Keep the RSS resource budget available.
inline bool GameHasStatusHeader(const Snapshot& frame){return GameUsesRssLayout(frame.presentation)&&!frame.detailRows.empty()&&
    frame.detailRows.front().primary.empty()&&!frame.detailRows.front().secondary.empty()&&frame.detailRows.front().iconTopic.empty();}
// Windows draws an empty tile when the whole notification, every size binding
// together, passes its payload limit. A binding then gives things up in this
// order, cheapest first: the artwork's alternate text (it repeats the title),
// the inter-row gap images, and only then resources, largest size first.
struct GameBindingTrim{bool iconAlt=true,rowGaps=true;std::size_t rowCap=static_cast<std::size_t>(-1);};
inline bool NextGameBindingTrim(GameBindingTrim& trim){
    if(trim.iconAlt){trim.iconAlt=false;return true;}
    if(trim.rowGaps){trim.rowGaps=false;return true;}
    trim.rowCap=(std::min)(trim.rowCap,GameTileRows(310,310));
    if(trim.rowCap<=1)return false;
    --trim.rowCap;return true;
}
inline std::size_t GameVisibleRowCount(const Snapshot& frame,int width,int height,std::size_t rowCap=static_cast<std::size_t>(-1)){
    const auto resources=(std::min)(GameTileRows(width,height,frame.presentation),rowCap);
    return (std::min)(frame.detailRows.size(),resources+(resources&&GameHasStatusHeader(frame)?1u:0u));
}
// Row spacing is a preference, not a reason to lose a resource. Five Default
// rows under RSS-sized titles only fit a Large tile when the gap is tight, so
// Default narrows it there. Custom keeps the exact configured value.
inline int GameEffectiveRowSpacing(const Snapshot& frame,int width,int height,std::size_t rowCap=static_cast<std::size_t>(-1)){
    const int spacing=frame.presentation.rowSpacing;
    return GameUsesRssLayout(frame.presentation)&&height>200&&GameVisibleRowCount(frame,width,height,rowCap)>4?(std::min)(spacing,2):spacing;
}
inline TextPresentation GameRowPresentation(const Snapshot& frame,const TextPresentation& effective,std::size_t index,int width=150,int height=150){auto p=effective;
    if(GameHasStatusHeader(frame)){
        if(index==0)p.secondaryLines=(std::max)(2,p.secondaryLines);
        else if(width>200&&height<=200)p.primaryLines=(std::min)(1,p.primaryLines);
    }return p;
}
struct GameRowGeometry {double textX=10,textWidth=0,iconX=0,iconSide=0;unsigned iconWeight=0,textWeight=100;};
inline GameRowGeometry ComputeGameRowGeometry(int width,bool available,const TextPresentation& presentation){GameRowGeometry row;const double full=(std::max)(0,width-20);row.textWidth=full;
    if(!available||presentation.iconPlacement==L"None"||full<=16)return row;
    const double desired=24.0*presentation.iconScalePercent/100.0,inner=full-8;
    row.iconWeight=static_cast<unsigned>((std::max)(1,(std::min)(40,static_cast<int>(std::lround(desired*100/inner)))));row.textWeight=100-row.iconWeight;
    row.iconSide=inner*row.iconWeight/100;row.textWidth=inner-row.iconSide;row.iconX=presentation.iconPlacement==L"Left"?10:width-10-row.iconSide;
    if(presentation.iconPlacement==L"Left")row.textX=10+row.iconSide+8;return row;
}
inline void AppendGameText(std::wstring& xml,const std::wstring& text,const TextPresentation& p,bool secondary,bool platformAlign=false){if(text.empty())return;
    xml+=L"<text hint-style=\""+(secondary?p.secondaryStyle:p.primaryStyle)+L"\" hint-wrap=\""+(p.wrap?L"true":L"false")+
        L"\" hint-maxLines=\""+std::to_wstring(p.wrap?(secondary?p.secondaryLines:p.primaryLines):1)+L"\""+
        (platformAlign?std::wstring{}:L" hint-align=\""+p.align+L"\"")+L">"+MediaXmlEscape(text)+L"</text>";
}
inline bool AppendGameTileBinding(std::wstring& xml,const wchar_t* binding,int width,int height,const Snapshot& frame,const std::wstring& background,
    const std::vector<MediaIndicatorImage>& icons={},const std::wstring& spacingUri={},const GameBindingTrim& trim={}){
    if(!binding||!*binding||frame.detailRows.empty()||height<150)return false;const auto p=GameTextPresentation(frame.presentation,width,height);
    // Attributes that only restate Windows' defaults cost about sixty bytes a
    // row, enough to push ten illustrated rows past the payload limit. Top
    // stacking is the default everywhere. Default's alignment is never a user
    // choice, so it follows the reading direction like any unstyled tile text;
    // Custom and RssHeadlines keep the alignment they name.
    const bool platformAlign=frame.presentation.preset==L"Default";
    xml+=L"<binding template=\""+std::wstring(binding)+L"\""+(p.stacking==L"top"?std::wstring{}:L" hint-textStacking=\""+p.stacking+L"\"")+L">";
    if(!background.empty())xml+=L"<image placement=\"background\" src=\""+MediaXmlEscape(background)+L"\"/>";
    const auto count=GameVisibleRowCount(frame,width,height,trim.rowCap);
    for(size_t index=0;index<count;++index){if(index&&trim.rowGaps&&p.rowSpacing>0&&!spacingUri.empty())xml+=L"<image src=\""+MediaXmlEscape(spacingUri)+L"\" hint-removeMargin=\"true\"/>";
        const auto rowPresentation=GameRowPresentation(frame,p,index,width,height);
        const auto image=index<icons.size()?icons[index]:MediaIndicatorImage{};const auto geometry=ComputeGameRowGeometry(width,!image.uri.empty(),p);
        const auto icon=[&]{if(geometry.iconWeight)xml+=L"<subgroup hint-weight=\""+std::to_wstring(geometry.iconWeight)+L"\" hint-textStacking=\"center\"><image src=\""+MediaXmlEscape(image.uri)+L"\""+
            (trim.iconAlt&&!image.label.empty()?L" alt=\""+MediaXmlEscape(image.label)+L"\"":std::wstring{})+L" hint-removeMargin=\"true\"/></subgroup>";};
        xml+=L"<group>";if(p.iconPlacement==L"Left")icon();xml+=L"<subgroup"+(geometry.iconWeight?L" hint-weight=\""+std::to_wstring(geometry.textWeight)+L"\"":std::wstring{})+L">";
        AppendGameText(xml,frame.detailRows[index].primary,rowPresentation,false,platformAlign);
        if(!frame.detailRows[index].primary.empty()&&!frame.detailRows[index].secondary.empty()&&p.gapLines)xml+=L"<text hint-style=\"caption\" hint-minLines=\""+std::to_wstring(p.gapLines)+L"\" hint-maxLines=\""+std::to_wstring(p.gapLines)+L"\"> </text>";
        AppendGameText(xml,frame.detailRows[index].secondary,rowPresentation,true,platformAlign);xml+=L"</subgroup>";if(p.iconPlacement==L"Right")icon();xml+=L"</group>";
    }xml+=L"</binding>";return true;
}
}}
