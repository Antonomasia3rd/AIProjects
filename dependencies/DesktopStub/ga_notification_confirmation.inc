// Interactive confirmations are deliberately scoped to this resident session.
// A toast can never carry executable settings or approve an operation after exit.
#include "../notification_confirmation.h"
#include <functional>
#include <deque>
static constexpr UINT WM_APP_NOTIFICATION_CONFIRMATION=WM_APP+131;
static std::mutex g_confirmationMutex;
static aip::notifications::ConfirmationRegistry g_confirmations;
static std::map<std::wstring,std::function<void()>> g_confirmationCallbacks;
static std::deque<std::wstring> g_confirmationActions;
#ifdef DESKTOPSTUB_INERT_HARDWARE
static bool (*g_testNotificationConfirmationToast)(const std::wstring&,const std::wstring&,const std::wstring&,const std::wstring&)=nullptr;
#endif

static std::wstring UserConfirmationProfile()
{
    std::lock_guard<std::mutex> lock(g_pathMutex);
    auto profile=g_iniPath;
    std::transform(profile.begin(),profile.end(),profile.begin(),[](wchar_t c){return static_cast<wchar_t>(towlower(c));});
    return profile;
}
static void QueueUserConfirmationAction(const std::wstring& arguments)
{
    auto action=arguments;
    aip::notifications::ConfirmationAction parsed;
    if(!aip::notifications::ParseConfirmationAction(action,parsed)){
        if(arguments.compare(0,6,L"--ini ")!=0||arguments.size()>33000)return;
        int count=0;auto raw=CommandLineToArgvW((L"DesktopStub.exe "+arguments).c_str(),&count);if(!raw)return;
        struct Release{LPWSTR* value;~Release(){LocalFree(value);}} release{raw};
        std::vector<std::wstring> values;for(int i=0;i<count;++i)values.emplace_back(raw[i]?raw[i]:L"");
        aip::notifications::ConfirmationLaunch launch;bool recognized=false;
        if(!aip::notifications::ParseConfirmationLaunch(values,launch,recognized)||launch.review)return;
        auto profile=launch.profile;std::transform(profile.begin(),profile.end(),profile.begin(),[](wchar_t ch){return static_cast<wchar_t>(towlower(ch));});
        if(profile!=UserConfirmationProfile())return;action=std::move(launch.action);
    }
    {
        std::lock_guard<std::mutex> lock(g_confirmationMutex);
        if(g_confirmationActions.size()>=64)return;
        g_confirmationActions.push_back(action);
    }
#ifndef DESKTOPSTUB_TEST_NOTIFICATION_TOAST
    if(const HWND mainHwnd=GetMainHwnd())PostMessageW(mainHwnd,WM_APP_NOTIFICATION_CONFIRMATION,0,0);
#endif
}

#if !defined(DESKTOPSTUB_INERT_HARDWARE) && !defined(DESKTOPSTUB_TEST_NOTIFICATION_TOAST)
struct NativeUserConfirmation
{
    winrt::Windows::UI::Notifications::ToastNotification toast{nullptr};
    winrt::Windows::UI::Notifications::ToastNotifier notifier{nullptr};
    winrt::event_token activated{},dismissed{},failed{};
};
static std::map<std::wstring,NativeUserConfirmation> g_nativeConfirmations;
// Dedicated MTA worker keeps WinRT toast objects and event tokens alive while
// confirmations are pending without initializing MTA on the UI thread or
// pairing RoInitialize/RoUninitialize across threads.
struct NativeConfirmationMta
{
    std::mutex mutex;
    std::condition_variable cv;
    std::deque<std::function<void(bool)>> tasks;
    std::thread worker;
    std::shared_ptr<std::atomic<bool>> workerStopToken;
    size_t activeTasks=0;
    bool shuttingDown=false;

    ~NativeConfirmationMta(){Shutdown();}

    void Shutdown(){StopIfIdle(true);}

    bool Run(std::function<void(bool)> fn)
    {
        std::mutex doneMutex;
        std::condition_variable doneCv;
        bool done=false;
        {
            std::lock_guard<std::mutex> lock(mutex);
            if(shuttingDown)return false;
            if(!worker.joinable()){
                auto stopToken=std::make_shared<std::atomic<bool>>(false);
                try{
                    worker=std::thread([this,stopToken](){
                        const HRESULT initialized=RoInitialize(RO_INIT_MULTITHREADED);
                        const bool mtaReady=SUCCEEDED(initialized)||initialized==RPC_E_CHANGED_MODE;
                        for(;;){
                            std::function<void(bool)> task;
                            {
                                std::unique_lock<std::mutex> lk(mutex);
                                cv.wait(lk,[this,&stopToken](){return stopToken->load(std::memory_order_acquire)||!tasks.empty();});
                                if(tasks.empty()&&stopToken->load(std::memory_order_acquire))break;
                                task=std::move(tasks.front());
                                tasks.pop_front();
                            }
                            task(mtaReady);
                        }
                        if(SUCCEEDED(initialized))RoUninitialize();
                    });
                    workerStopToken=std::move(stopToken);
                }catch(...){
                    return false;
                }
            }
            ++activeTasks;
            tasks.push_back([this,&fn,&doneMutex,&doneCv,&done](bool mtaReady){
                try{fn(mtaReady);}catch(...){}
                {
                    std::lock_guard<std::mutex> lk(mutex);
                    if(activeTasks>0)--activeTasks;
                }
                {
                    std::lock_guard<std::mutex> lk(doneMutex);
                    done=true;
                }
                doneCv.notify_one();
            });
        }
        cv.notify_one();
        std::unique_lock<std::mutex> lk(doneMutex);
        doneCv.wait(lk,[&](){return done;});
        return true;
    }

    void StopIfIdle(bool force=false)
    {
        std::thread toJoin;
        std::shared_ptr<std::atomic<bool>> stopToken;
        {
            std::lock_guard<std::mutex> lock(mutex);
            if(force)shuttingDown=true;
            if(!worker.joinable())return;
            if(!force){
                if(!tasks.empty()||activeTasks!=0)return;
                std::lock_guard<std::mutex> confLock(g_confirmationMutex);
                if(!g_nativeConfirmations.empty())return;
            }
            stopToken=std::move(workerStopToken);
            if(stopToken)stopToken->store(true,std::memory_order_release);
            toJoin=std::move(worker);
        }
        cv.notify_all();
        if(toJoin.joinable())toJoin.join();
    }
};
static NativeConfirmationMta g_nativeConfirmationMta;
static void RetireNativeUserConfirmations(std::vector<NativeUserConfirmation> records)
{
    if(records.empty())return;
    auto retire=[&records](bool){
        for(auto& record:records){
            if(record.toast){
                if(record.activated.value!=0){try{record.toast.Activated(record.activated);}catch(...){}record.activated={};}
                if(record.dismissed.value!=0){try{record.toast.Dismissed(record.dismissed);}catch(...){}record.dismissed={};}
                if(record.failed.value!=0){try{record.toast.Failed(record.failed);}catch(...){}record.failed={};}
            }
            if(record.notifier&&record.toast){try{record.notifier.Hide(record.toast);}catch(...){}}
            record.toast=nullptr;record.notifier=nullptr;
        }
        records.clear();
    };
    if(!g_nativeConfirmationMta.Run(retire))retire(false);
    g_nativeConfirmationMta.StopIfIdle();
}
static void PruneNativeUserConfirmations(const std::vector<aip::notifications::PendingConfirmation>& pending)
{
    std::vector<NativeUserConfirmation> removed;
    {
        std::lock_guard<std::mutex> lock(g_confirmationMutex);
        for(auto it=g_nativeConfirmations.begin();it!=g_nativeConfirmations.end();){
            const bool keep=std::any_of(pending.begin(),pending.end(),[&](const auto& row){return row.token==it->first;});
            if(keep){++it;continue;}
            removed.push_back(std::move(it->second));it=g_nativeConfirmations.erase(it);
        }
    }
    RetireNativeUserConfirmations(std::move(removed));
}
static bool ShowUserConfirmationToast(const std::wstring& key,const std::wstring& title,const std::wstring& message,const std::wstring& token)
{
    bool shown=false;
    const std::wstring yesText=IniReadS(L"Strings",L"NotificationConfirmationYes",L"Yes");
    const std::wstring noText=IniReadS(L"Strings",L"NotificationConfirmationNo",L"No");
    const std::wstring profile=UserConfirmationProfile();
    const std::wstring group=NotificationGroup();
    const bool dispatched=g_nativeConfirmationMta.Run([&](bool mtaReady){
        if(!mtaReady)return;
        NativeUserConfirmation record;
        try{
            using namespace winrt::Windows::UI::Notifications;
            UINT32 size=0;
            if(GetCurrentApplicationUserModelId(&size,nullptr)!=ERROR_INSUFFICIENT_BUFFER||size<2||size>1024)return;
            std::vector<wchar_t> id(size);
            if(GetCurrentApplicationUserModelId(&size,id.data())!=ERROR_SUCCESS)return;
            const auto manager=aip::AcquireUncachedActivationFactory<ToastNotificationManager,IToastNotificationManagerStatics>();
            record.notifier=manager.CreateToastNotifier(id.data());
            if(record.notifier.Setting()!=NotificationSetting::Enabled)return;
            const auto factory=aip::AcquireUncachedActivationFactory<winrt::Windows::Data::Xml::Dom::XmlDocument,winrt::Windows::Foundation::IActivationFactory>();
            auto xml=factory.ActivateInstance<winrt::Windows::Data::Xml::Dom::XmlDocument>();
            xml.LoadXml(aip::notifications::XMLConfirmationXml(title,message,token,yesText,noText,profile));
            const auto toastFactory=aip::AcquireUncachedActivationFactory<ToastNotification,IToastNotificationFactory>();
            record.toast=toastFactory.CreateToastNotification(xml);
            record.toast.Tag(aip::notifications::StableId(L"confirmation-"+key));record.toast.Group(group);
            const auto expires=winrt::clock::now()+std::chrono::minutes(5);
            record.toast.ExpirationTime(winrt::box_value(expires).as<winrt::Windows::Foundation::IReference<winrt::Windows::Foundation::DateTime>>());
            record.activated=record.toast.Activated([](const auto&,const winrt::Windows::Foundation::IInspectable& args) noexcept{
                try{auto action=args.as<ToastActivatedEventArgs>();QueueUserConfirmationAction(std::wstring(action.Arguments()));}catch(...){}
            });
            record.dismissed=record.toast.Dismissed([token](const auto&,const ToastDismissedEventArgs& args) noexcept{
                // TimedOut only hides the popup. Its Action Center buttons remain
                // usable until our own deadline, so it must not cancel consent.
                try{if(args.Reason()!=ToastDismissalReason::TimedOut)QueueUserConfirmationAction(L"confirm="+token+L"&choice=no");}catch(...){}
            });
            record.failed=record.toast.Failed([token](const auto&,const auto&) noexcept{try{QueueUserConfirmationAction(L"confirm="+token+L"&choice=no");}catch(...){}});
            {
                std::lock_guard<std::mutex> lock(g_confirmationMutex);
                g_nativeConfirmations.emplace(token,record);
            }
            record.notifier.Show(record.toast);
            shown=true;
        }catch(...){
            // Retire all handlers before releasing a partially constructed toast.
            // A failed display is never approval.
            {std::lock_guard<std::mutex> lock(g_confirmationMutex);g_nativeConfirmations.erase(token);}
            if(record.toast){
                if(record.activated.value!=0){try{record.toast.Activated(record.activated);}catch(...){}record.activated={};}
                if(record.dismissed.value!=0){try{record.toast.Dismissed(record.dismissed);}catch(...){}record.dismissed={};}
                if(record.failed.value!=0){try{record.toast.Failed(record.failed);}catch(...){}record.failed={};}
            }
            if(record.notifier&&record.toast){try{record.notifier.Hide(record.toast);}catch(...){}}
            record.toast=nullptr;record.notifier=nullptr;
            shown=false;
        }
    });
    if(!dispatched||!shown)g_nativeConfirmationMta.StopIfIdle();
    return dispatched&&shown;
}
static inline void ShutdownNativeUserConfirmations()
{
    g_nativeConfirmationMta.Shutdown();
}
#else
static void PruneNativeUserConfirmations(const std::vector<aip::notifications::PendingConfirmation>&){}
static inline void ShutdownNativeUserConfirmations(){}
static bool ShowUserConfirmationToast(const std::wstring& key,const std::wstring& title,const std::wstring& message,const std::wstring& token)
{
#ifdef DESKTOPSTUB_INERT_HARDWARE
    if(g_testNotificationConfirmationToast)return g_testNotificationConfirmationToast(key,title,message,token);
#endif
    (void)key;(void)title;(void)message;(void)token;return false;
}
#endif

static void PruneUserConfirmations()
{
    std::vector<aip::notifications::PendingConfirmation> pending;
    {
        std::lock_guard<std::mutex> lock(g_confirmationMutex);
        g_confirmations.Expire(GetTickCount64());pending=g_confirmations.Entries();
        for(auto it=g_confirmationCallbacks.begin();it!=g_confirmationCallbacks.end();){
            const bool keep=std::any_of(pending.begin(),pending.end(),[&](const auto& row){return row.token==it->first;});
            if(keep)++it;else it=g_confirmationCallbacks.erase(it);
        }
    }
    PruneNativeUserConfirmations(pending);
}
static void ClearUserConfirmations()
{
    {std::lock_guard<std::mutex> lock(g_confirmationMutex);g_confirmations.Clear();g_confirmationCallbacks.clear();g_confirmationActions.clear();}
    PruneNativeUserConfirmations({});
}
static inline void ShutdownUserConfirmations()
{
    ClearUserConfirmations();
    ShutdownNativeUserConfirmations();
}
static void DrainUserConfirmations()
{
    const auto profile=UserConfirmationProfile();
    for(;;){
        std::function<void()> approved;
        {
            std::lock_guard<std::mutex> lock(g_confirmationMutex);
            if(g_confirmationActions.empty())break;
            const auto arguments=std::move(g_confirmationActions.front());g_confirmationActions.pop_front();
            aip::notifications::ConfirmationAction action;
            if(!aip::notifications::ParseConfirmationAction(arguments,action))continue;
            auto resolved=g_confirmations.Resolve(action.token,action.choice,profile,GetTickCount64());
            if(resolved){
                auto callback=g_confirmationCallbacks.find(resolved->token);
                if(callback!=g_confirmationCallbacks.end()){
                    if(resolved->approved)approved=std::move(callback->second);
                    g_confirmationCallbacks.erase(callback);
                }
            }
        }
        if(approved&&g_running.load())approved();
    }
    PruneUserConfirmations();
}
static bool ConfirmUserOperation(HWND owner,const std::wstring& key,const std::wstring& title,const std::wstring& message,std::function<void()> accepted)
{
    if(!accepted||g_commandLine.renderOnly||g_commandLine.configureOnly||!g_running.load())return false;
    PruneUserConfirmations();
    bool toastAllowed=NotificationAllowed(true)&&IniReadI(L"Settings",L"NotificationConfirmations",1)!=0&&ConfiguredNotificationApi()==aip::notifications::Api::Toast;
#ifdef DESKTOPSTUB_INERT_HARDWARE
    if(g_testNotificationConfirmationToast)toastAllowed=IniReadI(L"Settings",L"NotificationConfirmations",1)!=0&&NotificationAllowed(true);
#endif
    if(toastAllowed){
        GUID guid{};wchar_t text[40]{};std::wstring token;
        if(SUCCEEDED(CoCreateGuid(&guid))&&StringFromGUID2(guid,text,40))for(wchar_t c:std::wstring(text))if(iswxdigit(c))token+=static_cast<wchar_t>(towlower(c));
        const auto profile=UserConfirmationProfile();
        bool added=false;
        {std::lock_guard<std::mutex> lock(g_confirmationMutex);added=g_confirmations.Add(key,token,profile,GetTickCount64());if(added)g_confirmationCallbacks[token]=accepted;}
        PruneUserConfirmations();
        if(added&&ShowUserConfirmationToast(key,title,message,token))return true;
        {std::lock_guard<std::mutex> lock(g_confirmationMutex);g_confirmations.CancelToken(token);g_confirmationCallbacks.erase(token);}
        PruneUserConfirmations();
    }
    // Classic balloons have no Yes/No buttons. An explicit menu action still
    // needs a usable confirmation when notifications are disabled/unavailable.
#ifdef DESKTOPSTUB_CONTENT_MESSAGEBOX
    const auto answer=DESKTOPSTUB_CONTENT_MESSAGEBOX(owner,message.c_str(),title.c_str(),MB_YESNO|MB_DEFBUTTON2|MB_ICONINFORMATION);
#else
    const auto answer=MessageBoxW(owner,message.c_str(),title.c_str(),MB_YESNO|MB_DEFBUTTON2|MB_ICONINFORMATION);
#endif
    if(answer!=IDYES)return false;
    accepted();return true;
}
