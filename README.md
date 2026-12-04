# Captain Logistics v0.1.1 — independent repository

This source repository builds **only** the optional CaptainLogistics.dll and its inventory ESM. It never builds, includes or overwrites PhoneTest.dll. It is an optional companion DLL explicitly loaded through the Captain Controls Logistics bridge ABI 1.1; it is not a standalone root-level SFSE plugin. Starfield 1.16.244.0 and the Captain Controls 0.5.28.2 bridge build are the initial test target.

## First GitHub build

1. Create a separate private GitHub repository, e.g. `Captain-Logistics`. Do not upload these files to the Captain Controls repository.
2. Extract the flat upload archive and upload all 12 files directly to the repository root, replacing existing files of the same name. Keep the existing `.github/workflows/build-logistics.yml` workflow. No src, test, or addon directories need to be uploaded. If setting up a new repository, create the workflow separately using the original workflow YAML. Commit to main or master.
3. In Actions, run **Build Captain Logistics** (also runs on pushes to main/master). If the workflow isn't shown, verify `.github/workflows/build-logistics.yml` is present and Actions are enabled.
4. Open the successful build, download `CaptainLogistics-v0.1.1-MO2`, extract the outer GitHub artifact ZIP and install **CaptainLogistics_v0.1.1_MO2.zip** through MO2.
5. Keep Captain Controls and the other addons enabled. The installed Captain Controls core needs the one-time Logistics bridge ABI 1.1 (provided separately). Enable `CaptainLogistics.esm`.

The local build equivalent is `Build-Logistics.ps1` from an x64 Visual Studio Developer PowerShell, with Python 3 installed. No StarPhone source checkout or xmake is needed to build the freight engine.

## Initial gameplay test

Back up your save and run Check for Errors on CaptainLogistics.esm in SF1Edit before playing. Board your home ship at New Atlantis. Captain Command -> Freight -> Browse contracts. Select a 20 kg medical shipment to Gagarin. Every 12 active seconds, 2 kg of actual cargo should be added, for a 120-second operation. Close the interface to confirm progress continues aboard. After loading, fly to Gagarin Landing normally. Unloading should begin after actual destination verification and remove ten batches of cargo. Payment (1,200 CR for this local job) should be issued to the ship cargo hold only after verified completion.

The module owns the job list, UI data, contract state, timers, cargo operations, receipts and payment. The core owns its existing UI renderer and safe game-task dispatch. No additional rendering hooks, no NPCs, no physical cargo placements. The core bridge is installed once; later freight-only builds should require updating only this addon, provided ABI 1.1 is unchanged.

## Limitations

One active shipment. Planetary ports only: New Atlantis, Gagarin Landing, Cydonia, New Homestead, Akila City, Neon, HopeTown and Paradiso. No orbital stations yet. Local jobs preferred where possible. Loading/unloading pause when the required ship, port, or safe game state is not verified. Do not transfer or edit freight/manifest items; do not switch ships while a job is active. The save-backed manifest does not independently encode ship identity across a reload. Payment uses a no-retry state, so ambiguous native payment requires review rather than automatically paying again. Dynamic Immersive Cargo should see actual cargo weight but has not been tested with this module. Finish/archive or cancel before removal; safest uninstall is returning to a pre-install save.

## Verification

The two portable C++20 suites were compiled and executed under Linux with warnings treated as errors: 15,238 policy checks and 257 end-to-end simulated checks passed. The ESM generator validated five record structures and weights. The prior 0.1.1 module code is unchanged. Windows compilation, SF1Edit validation, runtime bindings, actual native inventory operations, ship credit routing and in-game UI remain unverified. This is a source package, not an already compiled MO2 mod.
