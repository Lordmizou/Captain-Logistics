// Game-task-only host bridge. Freight DLL is optional and is never linked into
// PhoneTest.dll. No loader work on the render thread or in a game hook.
namespace FreightABI=LogisticsABI;
std::uint64_t g_freightEpoch=0;
HMODULE g_freightModule=nullptr;
FreightABI::DispatchFn g_freightDispatch=nullptr;
FreightABI::PageFn g_freightPage=nullptr;
bool g_freightTried=false;
std::string g_freightBridgeError;
std::chrono::steady_clock::time_point g_freightNextTick{};
bool FreightCurrent(std::uint64_t e){return CaptainOrderCurrent(e)&&!Stats::CaptainPatrolSaving();}
int FreightHostCurrent(std::uint64_t e){return FreightCurrent(e)?1:0;}
int FreightHostSafe(std::uint64_t e){
    if(!FreightCurrent(e)||GameMenuOpen(true))return 0;
    return !CaptainTransit::Capture(e,FreightCurrent,true).SuppressLocalContacts()&&FreightCurrent(e)?1:0;
}
std::uintptr_t FreightHostResolve(std::uint64_t id){return REL::ID(id).address();}
std::uint64_t FreightHostSave(){return Stats::CaptainPatrolSaveSerial();}
void* FreightHostForm(const char* file,std::uint32_t local){
    const RE::BSFixedString name{file};
    using Get=void*(*)(void*,std::uint32_t,void*,std::uint32_t,const RE::BSFixedString*);
    return reinterpret_cast<Get>(REL::ID(117382).address())(nullptr,0,nullptr,local,&name);
}
void FreightHostPlanet(void* ship,char* out,std::uint32_t size){
    if(!out||!size)return;
    const auto text=Stats::CaptainFreightPlanetName(ship);
    std::snprintf(out,size,"%s",text.c_str());
}
void FreightHostNotify(const char* text){if(text)Stats::HudNotify(text);}
void FreightHostLog(const char* text){if(text)REX::INFO("captain logistics module: {}",text);}
bool FreightEnabled(){
    if(Web::Find("captainlogistics")<0)return false;
    if(g_freightDispatch)return true;
    if(g_freightTried)return false;
    g_freightTried=true;
    // Deliberately inside a subdirectory so SFSE's root DLL scanner doesn't
    // mistake this optional, explicitly loaded companion for an SFSE plugin.
    wchar_t path[32768]{};
    const DWORD n=GetFullPathNameW(L"Data\\SFSE\\Plugins\\CaptainLogistics\\CaptainLogistics.dll",DWORD(std::size(path)),path,nullptr);
    if(!n||n>=std::size(path)){g_freightBridgeError="Freight module path is invalid.";return false;}
    auto module=LoadLibraryExW(path,nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if(!module){g_freightBridgeError="CaptainLogistics.dll not found or could not load (Windows error "+std::to_string(GetLastError())+"). Install the separate Logistics MO2 addon.";REX::WARN("{}",g_freightBridgeError);return false;}
    auto init=reinterpret_cast<FreightABI::InitFn>(GetProcAddress(module,"CaptainLogistics_Init"));
    auto dispatch=reinterpret_cast<FreightABI::DispatchFn>(GetProcAddress(module,"CaptainLogistics_Dispatch"));
    auto page=reinterpret_cast<FreightABI::PageFn>(GetProcAddress(module,"CaptainLogistics_Page"));
    FreightABI::Host host{};host.resolve=FreightHostResolve;host.current=FreightHostCurrent;host.save_serial=FreightHostSave;host.local_safe=FreightHostSafe;host.form_from_file=FreightHostForm;host.planet=FreightHostPlanet;host.notify=FreightHostNotify;host.log=FreightHostLog;
    host.misc=static_cast<std::uint8_t>(RE::FormType::kMISC);host.refr=static_cast<std::uint8_t>(RE::FormType::kREFR);host.achr=static_cast<std::uint8_t>(RE::FormType::kACHR);host.avif=static_cast<std::uint8_t>(RE::FormType::kAVIF);host.lctn=static_cast<std::uint8_t>(RE::FormType::kLCTN);
    if(!init||!dispatch||!page||!init(&host)){FreeLibrary(module);g_freightBridgeError="Logistics DLL/API version mismatch. Install matching core bridge and addon.";REX::WARN("{}",g_freightBridgeError);return false;}
    g_freightModule=module;g_freightDispatch=dispatch;g_freightPage=page;g_freightBridgeError.clear();REX::INFO("captain logistics: optional DLL connected (ABI 1.1)");return true;
}
bool FreightCall(FreightABI::Op op,int job=0){
    if(!FreightEnabled())return false;
    FreightABI::View v{};
    const auto epoch=g_captainLoadEpoch.load(std::memory_order_acquire);
    if(!g_freightDispatch(op,epoch,job,&v)||v.version!=FreightABI::Version||v.size!=sizeof(v)){
        // Module stays mapped for the lifetime of the game; stop dispatching
        // after an ABI or execution failure. No repeated native attempts.
        g_freightDispatch=nullptr;g_freightPage=nullptr;g_freightBridgeError="Logistics module stopped. See PhoneTest.log and restart the game.";REX::WARN("{}",g_freightBridgeError);return false;
    }
    if(epoch!=g_captainLoadEpoch.load(std::memory_order_acquire))return false;
    g_freightEpoch=epoch;return true;
}
void ResetCaptainLogistics(){
    g_freightEpoch=0;g_freightNextTick={};
    if(g_freightDispatch)FreightCall(FreightABI::Reset);
}
void TickCaptainLogistics(){
    // No DLL load or native queries if addon JSON absent. Once installed,
    // only one cheap dispatch per second, even with multiple monitors.
    const auto now=std::chrono::steady_clock::now();if(now<g_freightNextTick)return;
    g_freightNextTick=now+std::chrono::milliseconds(1000);
    const auto epoch=g_captainLoadEpoch.load(std::memory_order_acquire);
    if(!FreightCurrent(epoch))return;
    if(!FreightEnabled())return;
    FreightCall(FreightABI::Tick);
}
