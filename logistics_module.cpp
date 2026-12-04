// Captain Logistics: isolated native freight adapter, exact 1.16.244 bindings.
// This translation unit is built ONLY into CaptainLogistics.dll.
#include "logistics_abi.h"
#include "captain_logistics_policy.h"
#include "logistics_engine.h"
#include "logistics_layout.h"
#include "ground_plan.h"
#include "multi_freight.h"
#include "multi_layout.h"
#include <windows.h>
#include <chrono>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <utility>
#include <exception>
namespace {
using namespace CaptainLogistics;
LogisticsABI::Host host{};
bool initialized=false;
using CurrentFn=bool(*)(std::uint64_t);
constexpr std::array<std::uint8_t,7> GlobalValueReader{0xC4,0xC1,0x7A,0x10,0x40,0x48,0xC3};
constexpr std::uint32_t CargoAV=0x2DC, CreditsForm=0xF;
enum class Type { kMISC,kREFR,kACHR,kAVIF,kLCTN };
std::uint8_t TypeCode(Type t){switch(t){case Type::kMISC:return host.misc;case Type::kREFR:return host.refr;case Type::kACHR:return host.achr;case Type::kAVIF:return host.avif;case Type::kLCTN:return host.lctn;}return 0;}
std::uintptr_t Resolve(std::uint64_t id){return host.resolve(id);}
std::string PlanetName(void* ship){char buf[256]{};host.planet(ship,buf,sizeof(buf));buf[sizeof(buf)-1]=0;return buf;}
void Log(const std::string& msg){host.log(msg.c_str());}
bool Current(std::uint64_t e){return initialized&&host.current(e)!=0;}
        template<class T> bool ReadAt(const void* ptr, std::size_t offset, T& out)
        {
            SIZE_T got = 0;
            return ptr && offset <= std::numeric_limits<std::uintptr_t>::max() - reinterpret_cast<std::uintptr_t>(ptr) &&
                ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(reinterpret_cast<std::uintptr_t>(ptr) + offset),
                                  &out, sizeof(T), &got) && got == sizeof(T);
        }
        std::uintptr_t Base() { return reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)); }
        bool Bindings()
        {
            const auto base = Base();
            const auto* module = reinterpret_cast<const void*>(base);
            std::uint32_t pe = 0, signature = 0, stamp = 0, image = 0;
            std::array<std::uint8_t, GlobalValueReader.size()> globalReader{};
            return ReadAt(module, 0x3C, pe) && pe < 0x1000 && ReadAt(module, pe, signature) && signature == 0x4550 &&
                ReadAt(module, pe + 8, stamp) && stamp == 0x6A1E0C18 &&
                ReadAt(module, pe + 24 + 56, image) && image == 0x089C2000 &&
                Resolve(118012) == base + 0x2050110 &&
                ReadAt(reinterpret_cast<const void*>(Resolve(118012)), 0, globalReader) &&
                globalReader == GlobalValueReader &&
                Resolve(117382) == base + 0x200A5A0 && // Game.GetFormFromFile, full/small/medium IDs
                Resolve(47401) == base + 0x5DE3B0 &&
                Resolve(47496) == base + 0x5E3E30 &&
                Resolve(922868) == base + 0x5F43230 &&
                Resolve(102957) == base + 0x1A6BD50 && // owned home ship
                Resolve(119881) == base + 0x2116840 && // ship containing player
                Resolve(35647) == base + 0x2B6C20 &&
                Resolve(38742) == base + 0x384600 &&
                Resolve(118329) == base + 0x2073730 &&
                Resolve(118296) == base + 0x2070770 &&
                Resolve(118304) == base + 0x20712C0 &&
                Resolve(117986) == base + 0x204D610 &&
                Resolve(117987) == base + 0x204D6A0 &&
                Resolve(118506) == base + 0x208B9A0 && // GetWeightInContainer
                Resolve(119909) == base + 0x2119F60 &&
                Resolve(120230) == base + 0x2139810 &&
                Resolve(63412) == base + 0xB4E650;
        }
        struct Guard
        {
            std::uint64_t context = 0;
            CurrentFn check = nullptr;
            bool Current() const { return check && check(context); }
        };
        struct Owned
        {
            void* value = nullptr;
            Owned() = default;
            Owned(const Owned&) = delete;
            ~Owned() { if (value) reinterpret_cast<void (*)(void*)>(Resolve(38742))(value); }
            void Copy(void* source)
            { reinterpret_cast<void** (*)(void**, void* const*)>(Resolve(35647))(&value, &source); }
        };
        bool FormType(void* form, Type expected)
        {
            std::uint8_t type = 0;
            std::uint32_t flags = 0, id = 0;
            return ReadAt(form, 0x2E, type) && type == TypeCode(expected) &&
                ReadAt(form, 0x20, flags) && !(flags & (0x20 | 0x800)) && ReadAt(form, 0x28, id) && id;
        }
        void* Lookup(std::uint32_t id)
        { return reinterpret_cast<void* (*)(std::uint32_t)>(Resolve(47401))(id); }
        std::uint32_t ID(void* form) { std::uint32_t id = 0; ReadAt(form, 0x28, id); return id; }
        void* Player()
        {
            void* player = nullptr;
            return ReadAt(reinterpret_cast<void*>(Resolve(922868)), 0, player) &&
                FormType(player, Type::kACHR) ? player : nullptr;
        }
        void* Aboard(void* player)
        { return reinterpret_cast<void* (*)(void*, bool)>(Resolve(119881))(player, true); }
        std::string CopyText(const char* value, std::size_t maximum)
        {
            std::string out;
            if (!value) return out;
            for (std::size_t i = 0; i <= maximum; ++i) {
                char ch = 0;
                if (!ReadAt(value, i, ch)) return {};
                if (!ch) return out;
                if (i == maximum || static_cast<unsigned char>(ch) < 0x20 || ch == 0x7F) return {};
                out.push_back(ch);
            }
            return {};
        }
        std::string Name(void* form)
        { return CopyText(reinterpret_cast<const char* (*)(void*)>(Resolve(47496))(form), 255); }
        float Value(void* ref, void* av, bool base = false)
        {
            using Get = float (*)(void*, std::uint32_t, void*, void*);
            return reinterpret_cast<Get>(Resolve(base ? 118296 : 118329))(nullptr, 0, ref, av);
        }
        std::int32_t Count(void* ref, void* item)
        { return reinterpret_cast<std::int32_t (*)(void*, std::uint32_t, void*, void*)>(Resolve(118304))(nullptr, 0, ref, item); }
        float CargoMass(void* ref)
        { return reinterpret_cast<float (*)(void*, std::uint32_t, void*)>(Resolve(118506))(nullptr, 0, ref); }
        bool InventoryBindings(void* player, void* ship)
        {
            const auto base = Base();
            std::uintptr_t playerV = 0, shipV = 0, playerAdd = 0, playerRemove = 0, shipAdd = 0, shipRemove = 0;
            return Resolve(452447) == base + 0x4CBC448 && // RTTI COL offset zero, not array[0]
                Resolve(413258) == base + 0x4B95FB8 &&
                ReadAt(player, 0, playerV) && playerV == Resolve(452447) &&
                ReadAt(ship, 0, shipV) && shipV == Resolve(413258) &&
                ReadAt(reinterpret_cast<void*>(playerV), 0x458, playerRemove) && playerRemove == base + 0x19480B0 &&
                ReadAt(reinterpret_cast<void*>(playerV), 0x4D0, playerAdd) && playerAdd == base + 0x18FD8A0 &&
                ReadAt(reinterpret_cast<void*>(shipV), 0x458, shipRemove) && shipRemove == base + 0xB66680 &&
                ReadAt(reinterpret_cast<void*>(shipV), 0x4D0, shipAdd) && shipAdd == base + 0xB4EF90;
        }
        struct RemoveRequest
        {
            void* object = nullptr;
            void* instance = nullptr;
            void* extra = nullptr;
            std::int32_t inventoryIndex = -1, count = 1;
            std::uint32_t reason = 24, padding = 0; // kScriptRemoveItem, same reason as authored RemoveItem
            void* destination = nullptr;
            void* dropPosition = nullptr;
            void* dropRotation = nullptr;
        };
        static_assert(sizeof(RemoveRequest) == 0x40);
        void Remove(void* ref, void* form, std::int32_t count)
        {
            RemoveRequest request;
            request.object = form; request.count = count;
            std::uint32_t resultHandle = 0;
            const auto* vtable = *static_cast<std::uintptr_t**>(ref);
            using Fn = void (*)(void*, std::uint32_t*, const RemoveRequest*);
            reinterpret_cast<Fn>(vtable[0x8B])(ref, &resultHandle, &request);
        }
        void Add(void* ref, void* form, std::int32_t count)
        {
            // MSVC passes a nontrivial BSTSmartPointer by address, even for an
            // empty extra-data pointer. Exact native 63423 dereferences r8.
            void* extra = nullptr;
            const auto* vtable = *static_cast<std::uintptr_t**>(ref);
            using Fn = void (*)(void*, void*, void**, std::int32_t, void*, std::uint32_t);
            reinterpret_cast<Fn>(vtable[0x9A])(ref, form, &extra, count, nullptr, 23); // kScriptAddItem
        }
namespace Native {
    struct Result {bool ok=false;std::string message;};
    namespace {
        using namespace CaptainLogistics;
        constexpr char FreightPlugin[]="CaptainLogistics.esm";
        constexpr std::uint32_t ManifestID=0x803, CompletedID=0x804;
        void* FreightForm(std::uint32_t local){
            auto* form=host.form_from_file(FreightPlugin,local);
            return FormType(form,Type::kMISC)?form:nullptr;
        }
        struct NativeState {
            Owned player,ship;
            void *manifest=nullptr,*completed=nullptr,*credits=nullptr,*av=nullptr;
            std::array<void*,GoodsCount> freight{};
            std::array<void*,Slots> manifests{};
            std::array<std::array<void*,GoodsCount>,Slots> allFreight{};
            Observation view; Fleet fleet;
            std::uint64_t save=0;
        };
        bool Parked(void* ship,Guard guard){
            if(!guard.Current()||!FormType(ship,Type::kREFR))return false;
            void* cell=nullptr;
            const auto* galaxy=Lookup(0x18343);
            if(!galaxy||!ReadAt(ship,0xB0,cell)||!cell||cell==galaxy||!guard.Current())return false;
            const bool landed=reinterpret_cast<bool(*)(void*)>(Resolve(119909))(ship);
            const bool docked=reinterpret_cast<bool(*)(void*)>(Resolve(120230))(ship);
            const bool space=reinterpret_cast<bool(*)(void*,bool)>(Resolve(63482))(ship,false);
            return guard.Current()&&landed&&!docked&&!space;
        }
        bool SameNative(const NativeState& s,Guard guard){
            if(!guard.Current()||host.save_serial()!=s.save||Player()!=s.player.value)return false;
            Owned latest;
            reinterpret_cast<void**(*)(void*,void**)>(Resolve(102957))(s.player.value,&latest.value);
            if(!guard.Current()||latest.value!=s.ship.value)return false;
            // Being aboard is no longer required when the actual home ship is parked.
            const bool authorized=Aboard(s.player.value)==s.ship.value||Parked(s.ship.value,guard);
            return authorized&&guard.Current()&&host.save_serial()==s.save&&Player()==s.player.value;
        }
        float ItemMass(void* form){return reinterpret_cast<float(*)(void*,std::uint32_t,void*)>(Resolve(117987))(nullptr,0,form);}
        bool Read(NativeState& s,Guard guard,int slot=0){
            auto& o=s.view;
            s.save=host.save_serial();
            if(!guard.Current()||!Bindings()||Resolve(63482)!=Base()+0xB58D50){o.status="Runtime or save is not ready.";return false;}
            auto* player=Player();if(!player||!guard.Current()){o.status="Load a save.";return false;}
            s.player.Copy(player);
            reinterpret_cast<void**(*)(void*,void**)>(Resolve(102957))(player,&s.ship.value);
            void* cell=nullptr;void* playerCell=nullptr;
            if(!guard.Current()||!FormType(s.ship.value,Type::kREFR)||!ReadAt(player,0xB0,playerCell)||!playerCell||
                !ReadAt(s.ship.value,0xB0,cell)||!cell||!InventoryBindings(player,s.ship.value)){
                o.status="Home ship or inventory is unavailable; service will resume when verified.";return false;
            }
            if(Aboard(player)!=s.ship.value&&!Parked(s.ship.value,guard)){
                o.status="Home ship is not confirmed parked. Freight paused.";return false;
            }
            // Transit suppression is the same fail-closed gate used by Fuel.
            if(!host.local_safe(guard.context)||!guard.Current()){
                o.status="Freight paused during grav transit.";return false;
            }
            s.completed=FreightForm(CompletedID);
            s.credits=Lookup(CreditsForm);s.av=Lookup(CargoAV);
            if(!s.completed||!FormType(s.credits,Type::kMISC)||!FormType(s.av,Type::kAVIF)||
                !guard.Current()||ItemMass(s.completed)!=0){o.status="Install and enable the matching CaptainLogistics.esm.";return false;}
            // Every slot has disjoint real freight items. Read all in one held
            // ship snapshot; mutations in any slot revalidate shared reservations.
            for(int j=0;j<Slots;++j){
                auto* m=FreightForm(SlotManifestID(j));s.manifests[j]=m;
                if(!m||!guard.Current()||ItemMass(m)!=0){o.status="Install Logistics 0.3.0 ESM with four manifest slots.";return false;}
                s.fleet.marker[j]=Count(player,m);
                for(int i=0;i<GoodsCount;++i){
                    auto* f=FreightForm(SlotCargoID(j,i));s.allFreight[j][i]=f;
                    if(!f||!guard.Current()||ItemMass(f)!=1){o.status="Freight records or mass do not match.";return false;}
                    s.fleet.cargo[j][i]=Count(s.ship.value,f);
                    if(Count(player,f)!=0){o.status="Return all contract freight to the ship cargo hold.";return false;}
                }
            }
            s.manifest=s.manifests[slot];s.freight=s.allFreight[slot];
            o.ship=ID(s.ship.value);o.shipName=Name(s.ship.value);if(o.shipName.empty())o.shipName="Home ship";
            o.capacity=Value(s.ship.value,s.av);o.used=CargoMass(s.ship.value);
            o.marker=s.fleet.marker[slot];o.cargo=s.fleet.cargo[slot];o.completed=Count(player,s.completed);
            o.shipCredits=Count(s.ship.value,s.credits);o.playerCredits=Count(player,s.credits);
            if(!guard.Current()||!SameNative(s,guard))return false;
            o.landed=reinterpret_cast<bool(*)(void*)>(Resolve(119909))(s.ship.value);
            o.docked=reinterpret_cast<bool(*)(void*)>(Resolve(120230))(s.ship.value);
            const bool space=reinterpret_cast<bool(*)(void*,bool)>(Resolve(63482))(s.ship.value,false);
            if(!guard.Current()||(o.landed&&(o.docked||space||cell==Lookup(0x18343)))){o.status="Ship is transitioning; freight paused.";return false;}
            void* loc=reinterpret_cast<void*(*)(void*)>(Resolve(63412))(s.ship.value);
            if(FormType(loc,Type::kLCTN)){o.location=ID(loc);o.place=Name(loc);}
            if(o.landed&&!o.docked&&o.location&&(o.location>>24)==0&&guard.Current()){
                o.body=PlanetName(s.ship.value);
                o.port=MatchPort(o.place,o.body);
            }
            if(!guard.Current()||!SameNative(s,guard)){o.status="Ship or save changed.";return false;}
            o.ready=true;s.fleet.common=o;o=s.fleet.Slot(slot);
            if(!Valid(o)){o.ready=false;o.status="Cargo readings are unavailable.";return false;}
            return true;
        }
        bool Adjust(void* ref,void* item,int before,int after,Guard guard){
            if(!guard.Current()||before<0||after<0||Count(ref,item)!=before)return false;
            if(after>before)Add(ref,item,after-before);
            else if(after<before)Remove(ref,item,before-after);
            return guard.Current()&&Count(ref,item)==after;
        }
        bool StillPort(const NativeState& s,Guard guard){
            if(!SameNative(s,guard)||!Service(s.view)||!host.local_safe(guard.context))return false;
            if(!reinterpret_cast<bool(*)(void*)>(Resolve(119909))(s.ship.value)||
                reinterpret_cast<bool(*)(void*)>(Resolve(120230))(s.ship.value))return false;
            auto* loc=reinterpret_cast<void*(*)(void*)>(Resolve(63412))(s.ship.value);
            return guard.Current()&&FormType(loc,Type::kLCTN)&&ID(loc)==s.view.location&&
                MatchPort(Name(loc),PlanetName(s.ship.value))==s.view.port&&SameNative(s,guard);
        }
        bool SameObservation(const Observation& a,const Observation& b){
            return a.ready&&b.ready&&a.ship==b.ship&&a.location==b.location&&a.port==b.port&&a.marker==b.marker&&
                a.completed==b.completed&&a.cargo==b.cargo;
        }
        Result Failure(const char* msg){Log(msg);return {false,msg};}
    }
    Fleet CaptureFleet(std::uint64_t context,CurrentFn current){
        NativeState s;if(!Read(s,{context,current})){s.fleet.common.ready=false;s.fleet.common.status=s.view.status;}return s.fleet;
    }
    Result ExecuteFleet(const Fleet& expected,int slot,const CaptainLogistics::Plan& plan,std::uint64_t context,CurrentFn current){
        using namespace CaptainLogistics;
        if(slot<0||slot>=Slots)return {false,"Invalid shipment slot."};
        const Guard guard{context,current};NativeState s;
        if(!Read(s,guard,slot))return {false,s.view.status};
        if(!SameFleet(s.fleet,expected))return {false,"Manifest, port or ship changed. Refresh the freight page."};
        auto fresh=FleetPrepare(s.fleet,slot,plan.kind,plan.job);
        if(!fresh||!SamePlan(*fresh,plan)||!SameNative(s,guard)||!InventoryBindings(s.player.value,s.ship.value))return {false,"Freight preflight refused."};
        if(plan.kind!=Kind::Archive&&!StillPort(s,guard))return {false,"Port changed; transfer refused."};
        auto* p=s.player.value;auto* ship=s.ship.value;
        if(plan.kind==Kind::Pay){
            // Commit the no-retry marker BEFORE the single credit addition.
            // If interrupted, stage 23 is a manual review, never a second pay.
            const auto before=Count(ship,s.credits),playerBefore=Count(p,s.credits);
            if(before<0||playerBefore<0||before>std::numeric_limits<int>::max()-plan.reward||!SameNative(s,guard))return {false,"Credit hold unavailable."};
            if(!Adjust(p,s.manifest,plan.marker,plan.nextMarker,guard))return Failure("Payment arm could not be verified; do not retry manually.");
            if(!StillPort(s,guard))return Failure("Payment armed but ship changed. Review receipt; no automatic retry.");
            Add(ship,s.credits,plan.reward);
            if(!guard.Current()||Count(ship,s.credits)!=before+plan.reward||Count(p,s.credits)!=playerBefore)
                return Failure("Credit destination could not be verified. Check ship cargo and wallet. No automatic retry.");
            if(!Adjust(p,s.manifest,plan.nextMarker,plan.nextMarker+1,guard))return Failure("Credits were delivered but receipt update failed; do not retry.");
            if(!Adjust(p,s.completed,s.view.completed,s.view.completed+1,guard))Log("payment verified; delivery counter update failed");
            Log("payment verified: "+std::to_string(plan.reward)+" credits, ship "+std::to_string(s.view.ship)+", contract "+std::to_string(plan.job));
            return {true,"Delivery complete. "+std::to_string(plan.reward)+" credits deposited in ship cargo."};
        }
        if(plan.delta){
            const int before=s.view.cargo[plan.good];
            if(!Adjust(ship,s.freight[plan.good],before,before+plan.delta,guard))return Failure("Freight transfer not verified. Do not retry until manifest is reconciled.");
            if(!StillPort(s,guard))return Failure("Ship changed during freight transfer; manifest requires review.");
        }
        if(!Adjust(p,s.manifest,plan.marker,plan.nextMarker,guard))return Failure("Freight manifest update could not be verified. Transfers stopped.");
        Log("slot "+std::to_string(slot+1)+" contract "+std::to_string(plan.job)+" action "+std::to_string(int(plan.kind))+" cargo delta "+std::to_string(plan.delta)+" manifest "+std::to_string(plan.marker)+" -> "+std::to_string(plan.nextMarker));
        if(plan.kind==Kind::Accept||plan.kind==Kind::BeginUnload||plan.kind==Kind::LoadBatch||plan.kind==Kind::UnloadBatch||plan.kind==Kind::Abort){
            // Read-only evidence for a later exterior staging trial. Never infer ground coordinates
            // from a ship interior, and never spawn a guessed base record or delete a world reference.
            if(guard.Current()){
                void* shipCell=nullptr;void* playerCell=nullptr;
                ReadAt(ship,0xB0,shipCell);ReadAt(p,0xB0,playerCell);
                Log("ground-scene probe: ship="+std::to_string(s.view.ship)+" port="+s.view.place+
                    " location="+std::to_string(s.view.location)+" shipCell="+std::to_string(ID(shipCell))+
                    " playerCell="+std::to_string(ID(playerCell))+" aboard="+std::to_string(Aboard(p)==ship)+
                    " contract="+std::to_string(plan.job)+" stage="+std::to_string(plan.nextMarker%Stages));
            }
        }
        return {true,plan.kind==Kind::Accept?"Contract accepted. Loading initiated.":plan.kind==Kind::Archive?"Receipt archived.":plan.kind==Kind::Abort?"Contract cancelled; no payment.":"Transfer step verified."};
    }
}

struct Backend {
    bool Current(std::uint64_t e){return ::Current(e);}
    bool Safe(std::uint64_t e){return Current(e)&&host.local_safe(e)!=0;}
    Fleet CaptureFleet(std::uint64_t e){return Native::CaptureFleet(e,::Current);}
    EngineResult ExecuteFleet(const Fleet& o,int slot,const Plan& p,std::uint64_t e){auto r=Native::ExecuteFleet(o,slot,p,e,::Current);return {r.ok,std::move(r.message)};}
    void Notify(const std::string& s){host.notify(s.c_str());}
};
Backend backend;
}
namespace {
FleetEngine<Backend> engine(backend);
std::atomic_flag dispatchBusy=ATOMIC_FLAG_INIT;
struct DispatchGuard { bool acquired=!dispatchBusy.test_and_set(std::memory_order_acquire); ~DispatchGuard(){if(acquired)dispatchBusy.clear(std::memory_order_release);} };
// Interface is deliberately loaded via the core on its game-task thread, not
// by the SFSE DLL scanner. No DllMain work, no imported PhoneTest symbols.
template<std::size_t N> void Copy(char (&buf)[N],const std::string& s){const auto n=std::min(s.size(),N-1);std::memcpy(buf,s.data(),n);buf[n]=0;}
void Fill(LogisticsABI::View& dst){
    const auto& fleet=engine.View();const int slot=fleet.DisplaySlot();const auto o=fleet.Slot(slot);dst={};dst.ready=o.ready;dst.landed=o.landed;dst.docked=o.docked;dst.ship=o.ship;dst.location=o.location;dst.port=o.port;dst.marker=o.marker;dst.completed=o.completed;dst.shipCredits=o.shipCredits;dst.playerCredits=o.playerCredits;
    for(int i=0;i<GoodsCount;++i){dst.cargo[i]=o.cargo[i];}
    dst.capacity=o.capacity;dst.used=o.used;dst.fault=engine.Fault()||(fleet.common.ready&&!fleet.Consistent());dst.remaining=engine.Remaining(slot);
    Copy(dst.shipName,o.shipName);Copy(dst.place,o.place);Copy(dst.body,o.body);Copy(dst.status,o.status);Copy(dst.message,engine.Message());
}
}
extern "C" __declspec(dllexport) int CaptainLogistics_Init(const LogisticsABI::Host* api){
    if(!api||api->version!=LogisticsABI::Version||api->size!=sizeof(LogisticsABI::Host)||!api->resolve||!api->current||!api->save_serial||!api->local_safe||!api->form_from_file||!api->planet||!api->notify||!api->log||!api->misc||!api->refr||!api->achr||!api->avif||!api->lctn)return 0;
    if(initialized)return 0;
    host=*api;initialized=true;Log("Captain Logistics 0.3.0 independent module initialized; ABI 1.1; four independent manifests and freight autopilot");return 1;
}
extern "C" __declspec(dllexport) int CaptainLogistics_Dispatch(std::uint32_t raw,std::uint64_t epoch,std::int32_t job,LogisticsABI::View* out){
    if(!initialized||!out||out->version!=LogisticsABI::Version||out->size!=sizeof(LogisticsABI::View)||raw>LogisticsABI::Resume)return 0;
    DispatchGuard lock;if(!lock.acquired)return 0;
    try{
        const double now=std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        engine.Dispatch(static_cast<LogisticsABI::Op>(raw),epoch,job,now);Fill(*out);return 1;
    }catch(const std::exception& ex){Log(std::string("Freight stopped: ")+ex.what());return 0;}catch(...){Log("Freight stopped: unexpected C++ error");return 0;}
}

extern "C" __declspec(dllexport) int CaptainLogistics_Page(const char* id,LogisticsABI::Page* out){
    if(!initialized||!id||!out||out->version!=LogisticsABI::Version||out->size!=sizeof(LogisticsABI::Page))return 0;
    DispatchGuard lock;if(!lock.acquired)return 0;
    try{
        auto blocks=MakeFleetPage(id,engine.View(),engine.Fault(),[&](int i){return engine.Remaining(i);},engine.Message());
        if(blocks.size()>LogisticsABI::MaxBlocks)return 0;
        out->count=static_cast<std::uint32_t>(blocks.size());
        for(std::size_t i=0;i<blocks.size();++i){auto& b=out->blocks[i];const auto& a=blocks[i];b={};b.kind=a.kind;b.fraction=a.fraction;b.fill=a.fill;b.stage=a.stage;Copy(b.text,a.text);Copy(b.value,a.value);Copy(b.target,a.target);}
        return 1;
    }catch(...){Log("Freight presentation stopped.");return 0;}
}

// Optional independent scene-plan export; older ABI 1.1 hosts ignore it.
extern "C" __declspec(dllexport) int CaptainLogistics_GroundPlan(const LogisticsABI::View* v,std::uint32_t* phase,std::uint32_t* mask){
    if(!initialized||!v||!phase||!mask)return 0;
    return CaptainLogistics::GroundPlan(*v,*phase,*mask)?1:0;
}

extern "C" __declspec(dllexport) int CaptainLogistics_Route(const LogisticsABI::View* v,LogisticsABI::RouteRequest* out){
    if(!initialized||!v||!out||v->version!=LogisticsABI::Version||v->size!=sizeof(LogisticsABI::View)||out->version!=LogisticsABI::Version||out->size!=sizeof(LogisticsABI::RouteRequest))return 0;
    DispatchGuard lock;if(!lock.acquired)return 0;
    if(engine.Fault()||!engine.View().DepartureReady()||engine.View().common.ship!=v->ship||!v->ready)return 0;
    const int requested=out->marker;
    for(int i=0;i<Slots;++i){const auto& f=engine.View();auto s=Decode(f.marker[i]);if(!s||s->stage!=11||(requested&&requested!=f.marker[i]))continue;
        auto local=*v;auto o=f.Slot(i);local.marker=o.marker;for(int g=0;g<GoodsCount;++g)local.cargo[g]=o.cargo[g];
        return CaptainLogistics::FreightRoute(local,*out)?1:0;
    }return 0;
}
