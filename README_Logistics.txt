CAPTAIN, NOT PILOT — LOGISTICS v0.2.1
Requires Captain Controls 0.5.28.2 WITH Logistics bridge ABI 1.1, Starfield 1.16.244.0.
Replace only the Logistics MO2 mod. Keep CaptainLogistics.esm enabled and the DLL in SFSE/Plugins/CaptainLogistics.
Freight Control -> Contracts -> destination -> shipment -> accept. Track progress in Active Shipment and Cargo Hold.
New jobs load/unload in three steps at start, midpoint and end. Larger jobs take longer. All spot routes repeatable after archiving a delivery. One active shipment. Planetary ports only.
Finish/archive an existing job before updating when possible. Original manifests retain their original ten-step schedule. New manifests are not compatible with older versions.
Do not transfer, sell, drop or console-edit freight or internal manifest items. Do not switch ships during a contract (especially across save/load).
Test on a backup save; verify the ESM in SF1Edit before play. To uninstall, finish/archive or cancel first, save, exit and disable the addon. Safest removal is to return to a pre-install save.

New jobs can continue while you leave the parked home ship, subject to revalidated ship/port identity. Sleep/wait uses elapsed real seconds, not simulated game hours. Never depart or swap ships during service. Read-only ground-scene probes appear in PhoneTest.log; this build does not spawn technicians or pallets.
