# EEzy Bundle installers

`.github/workflows/bundle.yml` builds `EEzy-Plugins-Bundle-macOS.pkg` and `EEzy-Plugins-Bundle-Windows-Setup.exe`
from the newest GitHub release of each plug-in (`resolve.sh` holds the plug-in list; add new plug-ins there and to the
workflow's `workflow_run` names). It runs after any plug-in workflow succeeds on main, weekly, and on demand, and skips
when no plug-in version changed. Output: release `bundle-v1.N` plus the rolling `bundle-latest` (stable links).

- macOS: `mac/build_pkg.sh` stages bundles in `/private/tmp`; `scripts/postinstall` copies them to the logged-in user's `~/Library/Audio/Plug-Ins`, strips quarantine, ad-hoc signs, deletes same-named `/Library` copies, restarts the AU registrar. Unsigned.
- Windows: `windows/build.ps1` generates an Inno Setup script (one component per VST3) and compiles it. Unsigned.
