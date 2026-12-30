// Shared menu text overrides are applied after construction, so dynamic
// settings keep their current value while users can rewrite the label.
static constexpr UINT ID_MENU_WORDING_EXPORT=59000, ID_MENU_WORDING_EDIT=59001, ID_MENU_WORDING_LITERAL=59002;
static std::mutex g_menuWordingMutex;
static std::map<std::wstring,std::wstring> g_menuWordingDefaults;
static std::wstring MenuTitleKey(const std::wstring& text) {
    unsigned long long hash=14695981039346656037ull;
    for(const auto ch:text){hash^=static_cast<unsigned>(ch);hash*=1099511628211ull;}
    return L"MenuTitle"+std::to_wstring(hash);
}
static void ApplyMenuWording(HMENU menu) {
    for(int i=0;i<GetMenuItemCount(menu);++i) {
        MENUITEMINFOW probe{sizeof(probe)};
        probe.fMask=MIIM_FTYPE|MIIM_ID|MIIM_SUBMENU|MIIM_STRING;
        if(!GetMenuItemInfoW(menu,i,TRUE,&probe)||(probe.fType&MFT_SEPARATOR))continue;
        std::wstring original;
        if(probe.cch>0) {
            if(probe.cch>65536)continue;
            std::vector<wchar_t> buffer(static_cast<std::size_t>(probe.cch)+1,L'\0');
            MENUITEMINFOW item{sizeof(item)};
            item.fMask=MIIM_FTYPE|MIIM_ID|MIIM_SUBMENU|MIIM_STRING;
            item.dwTypeData=buffer.data();
            item.cch=probe.cch+1;
            if(!GetMenuItemInfoW(menu,i,TRUE,&item)||(item.fType&MFT_SEPARATOR))continue;
            original.assign(buffer.data(),item.cch);
            probe=item;
        }
        if(probe.hSubMenu)ApplyMenuWording(probe.hSubMenu);
        if(!probe.hSubMenu&&!probe.wID)continue; // Provider values/status are data, not labels.
        const auto key=probe.hSubMenu?MenuTitleKey(original):L"Menu"+std::to_wstring(probe.wID);
        const auto colon=original.find(L": ");
        const auto fallback=colon==std::wstring::npos?original:original.substr(0,colon)+L": {value}";
        {std::lock_guard<std::mutex> lock(g_menuWordingMutex);g_menuWordingDefaults[key]=fallback;}
        auto text=IniReadS(L"Strings",key.c_str(),original.c_str());
        const auto token=text.find(L"{value}");
        if(token!=std::wstring::npos)text.replace(token,7,colon==std::wstring::npos?L"":original.substr(colon+2));
        MENUITEMINFOW replacement{sizeof(replacement)};replacement.fMask=MIIM_STRING;replacement.dwTypeData=text.data();
        SetMenuItemInfoW(menu,i,TRUE,&replacement);
    }
}
static void AppendMenuWordingSettings(HMENU menu) {
    HMENU child=aip::BeginTrayNestedMenu(menu);
    aip::AppendTrayMenuItem(child,ID_MENU_WORDING_EXPORT,IniReadS(L"Strings",L"MenuWordingExport",L"Add missing menu text defaults to INI"));
    aip::AppendTrayMenuItem(child,ID_MENU_WORDING_EDIT,IniReadS(L"Strings",L"MenuWordingEdit",L"Edit a text string..."));
    aip::AppendTrayMenuItem(child,ID_MENU_WORDING_LITERAL,IniReadS(L"Strings",L"DialogWordingEdit",L"Replace dialog wording..."));
    aip::EndTrayNestedMenu(menu,child,IniReadS(L"Strings",L"MenuWordingTitle",L"Interface wording"));
}
static bool DispatchMenuWordingCommand(HWND owner,UINT command) {
    if(command!=ID_MENU_WORDING_EXPORT&&command!=ID_MENU_WORDING_EDIT&&command!=ID_MENU_WORDING_LITERAL)return false;
    if(command==ID_MENU_WORDING_EXPORT) {
        std::vector<aip::IniSetting> defaults;
        std::vector<std::pair<std::wstring,std::wstring>> menuDefaults;
        {std::lock_guard<std::mutex> lock(g_menuWordingMutex);menuDefaults.assign(g_menuWordingDefaults.begin(),g_menuWordingDefaults.end());}
        for(const auto& item:menuDefaults){std::wstring value;if(!ReadIniValueCached(L"Strings",item.first.c_str(),value))defaults.push_back({L"Strings",item.first,item.second});}
        {std::lock_guard<std::mutex> lock(g_uiLiteralMutex);for(const auto& item:g_uiLiteralDefaults){std::wstring value;if(!ReadIniValueCached(L"Strings",item.first.c_str(),value))defaults.push_back({L"Strings",item.first,item.second});}}
        SaveSecondaryTileMenuSettings(owner,defaults);
        return true;
    }
    if(command==ID_MENU_WORDING_LITERAL) {
        const auto dialogTitle = IniReadS(L"Strings", L"DialogWordingTitle", L"Dialog wording");
        std::wstring original;
        if(ShowTextInputDialog(owner, dialogTitle, IniReadS(L"Strings", L"DialogWordingOriginalPrompt", L"Exact app-owned dialog title, prompt or message text to replace"), original, false)!=IDOK)return true;
        auto replacement=UiLiteralText(original);
        if(ShowTextInputDialog(owner, dialogTitle, IniReadS(L"Strings", L"DialogWordingReplacementPrompt", L"Replacement text"), replacement, true)==IDOK)SaveSecondaryTileMenuSettings(owner,{{L"Strings",UiLiteralKey(original),replacement}});
        return true;
    }
    const auto interfaceTitle = IniReadS(L"Strings", L"MenuWordingTitle", L"Interface wording");
    std::wstring key=L"Menu19002";
    if(ShowTextInputDialog(owner, interfaceTitle, IniReadS(L"Strings", L"MenuWordingKeyPrompt", L"INI key in [Strings] (export menu defaults to see keys; existing named Strings keys work too)"), key, true)!=IDOK)return true;
    std::wstring fallback;
    {std::lock_guard<std::mutex> lock(g_menuWordingMutex);const auto found=g_menuWordingDefaults.find(key);if(found!=g_menuWordingDefaults.end())fallback=found->second;}
    auto value=IniReadS(L"Strings",key.c_str(),fallback.c_str());
    if(ShowTextInputDialog(owner, interfaceTitle, IniReadS(L"Strings", L"MenuWordingReplacementPrompt", L"Replacement text. {value} keeps a menu setting's current value."), value, true)==IDOK&&SaveSecondaryTileMenuSettings(owner,{{L"Strings",key,value}})) {
        LoadUiStrings();
    }
    return true;
}
static void RemoveDirectMenuSeparators(HMENU menu) {
    for(int i=GetMenuItemCount(menu)-1;i>=0;--i) {
        MENUITEMINFOW item{sizeof(item)};item.fMask=MIIM_FTYPE;
        if(GetMenuItemInfoW(menu,i,TRUE,&item)&&(item.fType&MFT_SEPARATOR))DeleteMenu(menu,i,MF_BYPOSITION);
    }
}
