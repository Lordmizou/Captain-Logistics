"""Apply the Captain Logistics 0.1.1 bridge overlay AFTER the 0.5.28.2 patch.
All integration anchors must match exactly once. Abort build on mismatch.
No code is patched in a live game, only the temporary source checkout.
"""
from pathlib import Path
import shutil,sys
here=Path(__file__).resolve().parent
root=Path(sys.argv[1]).resolve()
src=root/'plugin'/'src'
changes={}
def get(rel):
    p=root/rel
    if p not in changes:changes[p]=p.read_text(encoding='utf-8-sig')
    return p,changes[p]
def replace(rel,old,new):
    p,t=get(rel);n=t.count(old)
    if n!=1:raise RuntimeError(f'{rel}: expected exactly one anchor, found {n}: {old[:120]!r}')
    changes[p]=t.replace(old,new,1)
# Native game adapter is in the separate DLL; core only exports guarded host services.
replace('plugin/src/stats.h','\tCaptainMonitorPolicy::WorldState CaptainMonitorState();','\tCaptainMonitorPolicy::WorldState CaptainMonitorState();\n\tstd::string CaptainFreightPlanetName(void* ship);')
replace('plugin/src/stats.cpp','\tstatic const CaptainOrbits::Index& CaptainBodyIndex() {','''\t// Freight service is based on the actual held home ship, never on a map selection.
\tstd::string CaptainFreightPlanetName(void* ship)
\t{
\t\tif (!ship || !CaptainRuntime() || kGetCurrentPlanet.address()!=CaptainBase()+0x2083A20) return {};
\t\tauto* planet=PlanetOf(ship);
\t\tstd::uint8_t type=0;
\t\tif (!planet || !CaptainReadAt(planet,0x2E,type) || type!=0xBA) return {};
\t\treturn CaptainFormName(FormID(planet));
\t}
\tstatic const CaptainOrbits::Index& CaptainBodyIndex() {''')
# Main menu, live page dispatcher, save reset, background tick.
replace('plugin/src/main.cpp','#include "captain_fuel.h"','#include "captain_fuel.h"\n#include "logistics_abi.h"')
replace('plugin/src/main.cpp','\t\tif(Web::Find("captainfuel")>=0)blocks.push_back(Web::Link("Fuel","captainfuel:home","Real Fuel status and supplies"));','\t\tif(Web::Find("captainfuel")>=0)blocks.push_back(Web::Link("Fuel","captainfuel:home","Real Fuel status and supplies"));\n\t\tif(Web::Find("captainlogistics")>=0)blocks.push_back(Web::Link("Freight","captainlogistics:home","Contracts and cargo operations"));')
replace('plugin/src/main.cpp','\tstd::vector<Web::Block> LivePage(const std::string& a_id)','\t#include "captain_logistics_bridge.inc"\n\t#include "captain_logistics_page.inc"\n\n\tstd::vector<Web::Block> LivePage(const std::string& a_id)')
replace('plugin/src/main.cpp','\t\tif(a_id.starts_with("@cc:fuel-"))return CaptainFuelPage(a_id);','\t\tif(a_id.starts_with("@cc:fuel-"))return CaptainFuelPage(a_id);\n\t\tif(a_id.starts_with("@cc:freight-"))return CaptainFreightPage(a_id);')
replace('plugin/src/main.cpp','\t\t\tg_captainFuelRequest={};g_captainFuelQuote={};g_captainFuelDetail.clear();','\t\t\tg_captainFuelRequest={};g_captainFuelQuote={};g_captainFuelDetail.clear();\n\t\t\tResetCaptainLogistics();')
replace('plugin/src/main.cpp','\t\tTickCaptainFollow();','\t\tTickCaptainFollow();\n\t\tTickCaptainLogistics();')
replace('plugin/src/main.cpp','\t\t\t\tconst bool once = (id.rfind("@cc:", 0) == 0','\t\t\t\tconst bool freightRead = id=="@cc:freight-home" || id=="@cc:freight-board" || id=="@cc:freight-active" || id=="@cc:freight-manifest" || id=="@cc:freight-history" || id.starts_with("@cc:freight-detail:");\n\t\t\t\tconst bool once = (!freightRead && id.rfind("@cc:", 0) == 0')
# The renderer uses the same cached Web::Block system, no extra render hook.
replace('plugin/src/web.h','\t\tkTransit,    // copied grav-drive state; no fabricated local contacts','\t\tkTransit,    // copied grav-drive state; no fabricated local contacts\n\t\tkFreight,    // freight-hold diagram; copied progress only')
replace('plugin/src/ui.cpp','sites[std::size_t(loc.site)].id == "captainfuel");','sites[std::size_t(loc.site)].id == "captainfuel" || sites[std::size_t(loc.site)].id == "captainlogistics");')
replace('plugin/src/ui.cpp','id == "captainfollowers" || id == "captainfuel") return false;','id == "captainfollowers" || id == "captainfuel" || id == "captainlogistics") return false;')
replace('plugin/src/ui.cpp','block.kind == Web::Kind::kOrbitRadar || block.kind == Web::Kind::kTransit || block.fraction >= 0;','block.kind == Web::Kind::kOrbitRadar || block.kind == Web::Kind::kTransit || block.kind == Web::Kind::kFreight || block.fraction >= 0;')
replace('plugin/src/ui.cpp','\t\tif (target == "@cc:quests") return { 0xE81C, "Q" };','\t\tif (target == "@cc:quests") return { 0xE81C, "Q" };\n\t\tif (target.starts_with("captainlogistics:") || target.starts_with("@cc:freight-")) return { 0xE7B8, "F" };')
replace('plugin/src/ui.cpp','"@cc:crew-group:2", "@cc:crew-group:3", "@cc:fuel-status", "@cc:fuel-shop"','"@cc:crew-group:2", "@cc:crew-group:3", "@cc:fuel-status", "@cc:fuel-shop",\n\t\t\t"@cc:freight-home", "@cc:freight-board", "@cc:freight-active", "@cc:freight-manifest", "@cc:freight-history"')
replace('plugin/src/ui.cpp','\t\t\t"@cc:follower-info:"\n','\t\t\t"@cc:follower-info:", "@cc:freight-detail:"\n')
replace('plugin/src/ui.cpp','\t\t\t\tconst bool captainClick = followerClick || fuelClick || (','''\t\t\t\tconst bool freightClick = CaptainLocal(w) && CaptainLocal(to) && Web::Sites()[std::size_t(w.site)].id == "captainlogistics" &&
\t\t\t\t\t(to.page.starts_with("@cc:freight-accept:") || to.page=="@cc:freight-archive" || to.page=="@cc:freight-abort-go" || to.page=="@cc:freight-resume");
\t\t\t\tconst bool captainClick = followerClick || fuelClick || freightClick || (''')
replace('plugin/src/ui.cpp','\t\t\tcase Web::Kind::kPower: {\n\t\t\t\tif (!powerPage || b.series.size() < 4) break;','''\t\t\tcase Web::Kind::kFreight: {
\t\t\t\tit.h=int(f*5.8f); break;
\t\t\t}
\t\t\tcase Web::Kind::kPower: {
\t\t\t\tif (!powerPage || b.series.size() < 4) break;''')
replace('plugin/src/ui.cpp','\t\t\tcase Web::Kind::kPower: {\n\t\t\t\tif (it.link < 0 || b.series.size() < 4) break;','''\t\t\tcase Web::Kind::kFreight: {
\t\t\t\tif(b.series.size()<2)break;
\t\t\t\tconst Rgb cyan{111,203,222}, amber{232,175,89}, dark{21,37,48}, steel{65,90,103};
\t\t\t\tconst int x=pad, w=c.w-2*pad, hh=it.h-int(f*.25f);
\t\t\t\tRect(c,x,iy,w,hh,dark);
\t\t\t\tFrame(c,x,iy,w,hh,1,steel);
\t\t\t\tconst auto label=b.text.Get();const auto sub=b.value.Get();
\t\t\t\tText(c,x+int(f*.4f),iy+int(f*.25f),Fit(label,f*.8f,w-int(f*.8f)).c_str(),f*.8f,cyan);
\t\t\t\t// Schematic hold: ten containers in two rows, no world geometry scan.
\t\t\t\tconst int left=x+int(f*.65f), topHold=iy+int(f*1.35f), holdW=w-int(f*1.3f), holdH=int(f*2.7f);
\t\t\t\tFrame(c,left,topHold,holdW,holdH,2,steel);
\t\t\t\tconst int filled=int(std::clamp(b.series[0],0.f,1.f)*10.f+.5f);
\t\t\t\tconst int unitW=(holdW-8)/5, unitH=(holdH-8)/2;
\t\t\t\tfor(int n=0;n<10;++n){
\t\t\t\t\tconst int cx=left+4+(n%5)*unitW, cy=topHold+4+(n/5)*unitH;
\t\t\t\t\tconst Rgb tint=n<filled?cyan:steel;
\t\t\t\t\tRect(c,cx+2,cy+2,std::max(1,unitW-4),std::max(1,unitH-4),tint,n<filled?.78f:.16f);
\t\t\t\t\tFrame(c,cx+2,cy+2,std::max(1,unitW-4),std::max(1,unitH-4),1,tint);
\t\t\t\t}
\t\t\t\tconst int barY=iy+int(f*4.32f),barW=w-int(f*1.3f);
\t\t\t\tRect(c,left,barY,barW,3,steel);
\t\t\t\tRect(c,left,barY,int(barW*std::clamp(b.series[0],0.f,1.f)),3,b.series[1]>=12&&b.series[1]<=21?amber:cyan);
\t\t\t\tText(c,left,iy+int(f*4.62f),Fit(sub,f*.7f,barW).c_str(),f*.7f,kText);
\t\t\t\tbreak;
\t\t\t}
\t\t\tcase Web::Kind::kPower: {
\t\t\t\tif (it.link < 0 || b.series.size() < 4) break;''')
# Force hidden local app even on old Web JSON loaders.
replace('plugin/src/web.cpp','if (a_site.id == "captainnav") a_site.hidden = true;','if (a_site.id == "captainnav" || a_site.id == "captainlogistics") a_site.hidden = true;')
# No file changes before every anchor has been checked.
# Reject mixed versions rather than silently reverting existing fixes.
for name in ('logistics_abi.h','captain_logistics_bridge.inc','captain_logistics_page.inc'):
    if not (here/'src'/name).is_file(): raise RuntimeError(f'Missing bridge source: {name}')
    if (src/name).exists(): raise RuntimeError(f'Bridge already present: {name}')
for p,t in changes.items():p.write_text(t,encoding='utf-8',newline='\n')
for name in ('logistics_abi.h','captain_logistics_bridge.inc','captain_logistics_page.inc'):
    shutil.copy2(here/'src'/name,src/name)
print('Captain Logistics bridge ABI 1.1: exact anchors matched. No freight engine or build target in core.')
