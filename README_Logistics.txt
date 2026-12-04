CAPTAIN, NOT PILOT — LOGISTICS v0.2.2
Requires Captain Controls 0.5.28.2 WITH Logistics bridge ABI 1.1, Starfield 1.16.244.0.
Replace only the Logistics MO2 mod. Keep CaptainLogistics.esm enabled and the DLL in SFSE/Plugins/CaptainLogistics.
Freight Control -> Contracts -> destination -> shipment -> accept. Track progress in Active Shipment and Cargo Hold.
New jobs load/unload in three steps at start, midpoint and end. Larger jobs take longer. All spot routes repeatable after archiving a delivery. One active shipment. Planetary ports only.
Finish/archive an existing job before updating when possible. Original manifests retain their original ten-step schedule. New manifests are not compatible with older versions.
Do not transfer, sell, drop or console-edit freight or internal manifest items. Do not switch ships during a contract (especially across save/load).
Test on a backup save; verify the ESM in SF1Edit before play. To uninstall, finish/archive or cancel first, save, exit and disable the addon. Safest removal is to return to a pre-install save.

New jobs can continue while you leave the parked home ship, subject to revalidated ship/port identity. Sleep/wait uses elapsed real seconds, not simulated game hours. Never depart or swap ships during service. Read-only ground-scene probes appear in PhoneTest.log; this build does not spawn technicians or pallets.

GROUND SCENE TRIAL (optional, requires clearance/scene core overlay 0.5.28.5)
Disabled by default. Cargo, payment and ESM unchanged.
Data/SFSE/Plugins/CaptainLogistics/GroundScene_<ship port ID, eight hex digits>.txt
Seven lines: 1 to enable (0 disables), staging location hex ID, then five
lines containing XMarker reference ID and NPC_ or STAT BASE form ID.
First two slots are technicians; last three are static cargo pallets. A pair
of zeros omits the slot. Anchor must be an explicitly placed XMarker (base
0000003B) in a clear exterior position in the player's currently loaded cell.
Use a disposable test save; never use unique/quest NPCs as bases. Runtime IDs
are save and load-order specific. First test one crate, then one generic NPC.
The mod logs exterior probe location and cell once per service operation.
The scene can begin only after an exterior visit to the configured staging
location; cargo service still proceeds while away. No NPC carrying or AI
packages are added. Created refs are marked for deletion on completion, abort,
port/ship change or pre-save. Actual engine removal and NPC placement require
in-game testing. Never delete or mark permanent scenery refs.
