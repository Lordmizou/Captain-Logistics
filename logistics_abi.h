#pragma once
// Versioned in-process ABI. No STL objects, game pointers in snapshots,
// allocation ownership or exceptions cross the DLL boundary.
#include <cstdint>
#include <cstddef>
#include <type_traits>
namespace LogisticsABI {
inline constexpr std::uint32_t Version=0x00010001;
enum Op : std::uint32_t { Reset=0, Tick=1, Refresh=2, Accept=3, Archive=4, Abort=5, Resume=6 };
struct Host {
    std::uint32_t version=Version, size=sizeof(Host);
    std::uintptr_t (*resolve)(std::uint64_t id)=nullptr;
    int (*current)(std::uint64_t epoch)=nullptr;
    std::uint64_t (*save_serial)()=nullptr;
    int (*local_safe)(std::uint64_t epoch)=nullptr;
    void* (*form_from_file)(const char* file,std::uint32_t local)=nullptr;
    void (*planet)(void* ship,char* out,std::uint32_t size)=nullptr;
    void (*notify)(const char*)=nullptr;
    void (*log)(const char*)=nullptr;
    std::uint8_t misc=0, refr=0, achr=0, avif=0, lctn=0;
};
struct View {
    std::uint32_t version=Version, size=sizeof(View);
    std::uint32_t ship=0,location=0;
    std::int32_t ready=0,landed=0,docked=0,port=-1,marker=-1,completed=-1,shipCredits=-1,playerCredits=-1;
    std::int32_t cargo[3]={-1,-1,-1};
    double capacity=0,used=0;
    std::int32_t fault=0,remaining=0;
    char shipName[256]{},place[256]{},body[256]{},status[512]{},message[512]{};
};
// Render-only wire blocks. All freight text, offers, and enable/disable rules
// live in the optional DLL; the host only maps these to existing Web blocks.
enum BlockKind : std::uint32_t { Heading=0, Paragraph=1, Note=2, Pair=3, Link=4, Graphic=5 };
struct Block { std::uint32_t kind=Paragraph; float fraction=-1.f, fill=0.f, stage=0.f; char text[512]{}, value[512]{}, target[128]{}; };
inline constexpr std::size_t MaxBlocks=32;
struct Page { std::uint32_t version=Version, size=sizeof(Page), count=0; Block blocks[MaxBlocks]{}; };
// Optional export; Host, View and Page layouts remain ABI 1.1.
struct RouteRequest {
    std::uint32_t version=Version, size=sizeof(RouteRequest), ship=0;
    std::int32_t marker=0;
    char system[64]{}, body[64]{}, destination[96]{};
};
using RouteFn=int(*)(const View*,RouteRequest*);
static_assert(std::is_standard_layout_v<RouteRequest> && std::is_trivially_copyable_v<RouteRequest>);
using PageFn=int(*)(const char*,Page*);
using InitFn=int(*)(const Host*);
using DispatchFn=int(*)(std::uint32_t,std::uint64_t,std::int32_t,View*);
static_assert(std::is_standard_layout_v<Host> && std::is_trivially_copyable_v<Host>);
static_assert(std::is_standard_layout_v<View> && std::is_trivially_copyable_v<View>);
static_assert(std::is_standard_layout_v<Page> && std::is_trivially_copyable_v<Page>);
}
