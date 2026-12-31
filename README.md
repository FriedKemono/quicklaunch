# Quick Launch

## While the game is running
AREDL Desktop can send a level or profile to the running game. In a level or the editor it opens after you leave.

## Release
Raise `version` in `mod.json`, then run `npm run ship`. GitHub builds the mod and publishes a release with the `.geode` file.

## Install / update / remove
Copy, overwrite or delete `local.quicklaunch.geode` in Geode's mods folder, with the game closed.
- Windows: `<Geometry Dash folder>/geode/mods/`
- Android: `Android/media/com.geode.launcher/game/geode/mods/`

## Launch
Give a level ID, or an account ID for a profile (level wins if both are given).

Windows:

    steam.exe -applaunch 322170 --geode:local.quicklaunch.level=128
    steam.exe -applaunch 322170 --geode:local.quicklaunch.profile=71

Android (from your app, Kotlin):

    val intent = Intent().apply {
        setClassName("com.geode.launcher", "com.geode.launcher.GeometryDashActivity")
        putExtra("quicklaunch_level", "128")   // or "quicklaunch_profile"; must be a String
        flags = Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_CLEAR_TASK
    }
    startActivity(intent)

Android (testing with adb):

    adb shell am start -n com.geode.launcher/.GeometryDashActivity --es quicklaunch_level 128

The target is read once, on a fresh start, so close the game before launching.
