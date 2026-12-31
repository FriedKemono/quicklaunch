# Quick Launch: developer guidelines

Read this whole file, then `src/main.cpp`, before changing anything.

## What the mod is
A Geode mod for Geometry Dash. It opens a level page or profile for an ID given at launch, or sent while the game runs. It is meant to be installed and started by AREDL Desktop (github.com/FriedKemono/aredl-desktop).

## Files
| File | Purpose |
| --- | --- |
| `src/main.cpp` | All mod code |
| `mod.json` | Mod ID, **version**, Geode and Geometry Dash versions |
| `CMakeLists.txt` | Build setup |
| `package.json`, `scripts/ship.js` | `npm run ship` |
| `.github/workflows/build.yml` | Builds Windows, Mac, Android64 and Android32, combines them, publishes the release |
| `README.md` | Release, install and launch instructions |
| `CHANGELOG.md` | One entry per version |

## How it works
- `readTarget` reads the launch argument `level` or `profile`. On Android it falls back to the Activity's string extras `quicklaunch_level` / `quicklaunch_profile`.
- `QuickLaunchMenu` (a hook on `MenuLayer`) acts once per game start. `level` wins over `profile`.
- `LevelFetcher` uses the saved level when it has a name and creator (keeps progress). Otherwise it searches online by ID, fills any missing name or creator into the saved copy,, and does nothing if the player has left the main menu.

- `readRequest` (checked twice a second once the main menu has appeared) reads `local.quicklaunch.request` from the mods folder, deletes it, and ignores it if older than 30 seconds. It never leaves a level or the editor: the request waits.

## Contract with AREDL Desktop
Changing any of these also needs a change in the app:
- Request file `local.quicklaunch.request` in the mods folder, containing `level ID` or `profile ID`; deleting it means "received"
- Mod ID `local.quicklaunch`
- Arguments `--geode:local.quicklaunch.level=ID` and `--geode:local.quicklaunch.profile=ID`
- Public repo `FriedKemono/quicklaunch`, release tag `vX.Y.Z`, one `.geode` file attached to the release

## Build pitfalls (read before writing C++)
- **Geode paths are not `std::filesystem::path`.** `dirs::getModsDir()` and other Geode folder functions return `asp::fs::Path`, which `std::filesystem` and `std::ifstream` do not accept (this broke the 1.0.1 build). Convert first: `std::filesystem::path(dirs::getModsDir().native())`.
- **Check types, not only names.** Before using a Geode function, read its declaration (return and parameter types) in the SDK version in `mod.json`. That a function exists does not mean its result fits a standard function.
- **If it was not compiled, say so**, and list each Geode call that was added. When a build fails, work from the compiler's `error:` lines; warnings from Geode's own files can be ignored.

## Rules for every change
1. Change only what is asked. Keep the code short and follow the style already there.
2. Keep Windows, Mac and Android building. Platform code goes inside `GEODE_IS_…` guards.
3. Never crash the game: check pointers and JNI calls, and treat launch input as untrusted.
4. Do not guess Geode or game APIs. Check them against the Geode docs and SDK for the version in `mod.json`.
5. Never write to save data or game files (the one exception: filling a saved level’s empty name or creator from the game server). Make no request beyond what a feature needs.
6. To release: raise `version` in `mod.json` and add a `CHANGELOG.md` entry (date `DD-MM-YYYY`, plain factual wording).
7. Update this file and `README.md` when behaviour or files change.
8. Deliver a zip named `quicklaunch-VERSION.zip` that extracts to one folder named `quicklaunch`, and end the reply with `npm run ship`.
9. Say what was not tested. Only a GitHub build proves it compiles, and only running the game proves it works.
