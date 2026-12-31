#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <chrono>
#include <filesystem>
#include <fstream>
#ifdef GEODE_IS_ANDROID
#include <Geode/cocos/platform/android/jni/JniHelper.h>
#endif

using namespace geode::prelude;

#ifdef GEODE_IS_ANDROID
// The Geode launcher does not forward Intent data as launch arguments,
// so read string extras from the game's Activity.
static std::optional<std::string> intentExtra(char const* key) {
    JniMethodInfo info;
    if (!JniHelper::getStaticMethodInfo(info, "com/geode/launcher/utils/GeodeUtils",
            "getLaunchArguments", "()Ljava/lang/String;")) return std::nullopt;

    auto env = info.env;
    env->DeleteLocalRef(info.classID);
    if (env->PushLocalFrame(16) != 0) return std::nullopt;

    std::optional<std::string> result;
    // every step is checked so a launcher update cannot crash the game
    auto ok = [env](auto ptr) {
        if (env->ExceptionCheck()) { env->ExceptionClear(); return false; }
        return ptr != nullptr;
    };
    do {
        auto base = env->FindClass("com/customRobTop/BaseRobTopActivity");
        if (!ok(base)) break;
        auto meField = env->GetStaticFieldID(base, "me", "Ljava/lang/ref/WeakReference;");
        if (!ok(meField)) break;
        auto ref = env->GetStaticObjectField(base, meField);
        if (!ok(ref)) break;
        auto get = env->GetMethodID(env->GetObjectClass(ref), "get", "()Ljava/lang/Object;");
        if (!ok(get)) break;
        auto activity = env->CallObjectMethod(ref, get);
        if (!ok(activity)) break;
        auto getIntent = env->GetMethodID(env->GetObjectClass(activity), "getIntent", "()Landroid/content/Intent;");
        if (!ok(getIntent)) break;
        auto intent = env->CallObjectMethod(activity, getIntent);
        if (!ok(intent)) break;
        auto getExtra = env->GetMethodID(env->GetObjectClass(intent), "getStringExtra", "(Ljava/lang/String;)Ljava/lang/String;");
        if (!ok(getExtra)) break;
        auto value = static_cast<jstring>(env->CallObjectMethod(intent, getExtra, env->NewStringUTF(key)));
        if (!ok(value)) break;
        result = JniHelper::jstring2string(value);
    } while (false);

    env->PopLocalFrame(nullptr);
    return result;
}
#endif

// Returns a positive ID, or 0 if missing or invalid
static int readTarget(std::string const& name) {
    auto value = Mod::get()->getLaunchArgument(name);
#ifdef GEODE_IS_ANDROID
    if (!value) value = intentExtra(("quicklaunch_" + name).c_str());
#endif
    if (!value) return 0;
    auto id = numFromString<int>(*value).unwrapOr(0);
    if (id <= 0) log::warn("Ignoring invalid {}: {}", name, *value);
    return std::max(id, 0);
}

// never take the player out of a level or the editor, and never interrupt a transition
static bool canOpen() {
    auto scene = CCDirector::get()->getRunningScene();
    return scene && !typeinfo_cast<CCTransitionScene*>(scene) && !PlayLayer::get() && !LevelEditorLayer::get();
}

static void showLevel(GJGameLevel* level) {
    CCDirector::get()->pushScene(CCTransitionFade::create(.5f, LevelInfoLayer::scene(level, false)));
}

class LevelFetcher : public LevelManagerDelegate {
    int m_id = 0;

    void finish(CCArray* levels) {
        auto manager = GameLevelManager::get();
        if (manager->m_levelManagerDelegate != this) return;
        manager->m_levelManagerDelegate = nullptr;
        // the player started a level or the editor meanwhile
        if (!canOpen()) return;

        auto saved = manager->getSavedLevel(m_id);
        if (levels) {
            for (auto level : CCArrayExt<GJGameLevel*>(levels)) {
                if (level->m_levelID.value() != m_id) continue;
                if (!saved) return showLevel(level);
                // keep the saved copy (it has the progress) and fill in what it was missing
                if (saved->m_levelName.empty()) saved->m_levelName = level->m_levelName;
                if (saved->m_creatorName.empty()) saved->m_creatorName = level->m_creatorName;
                return showLevel(saved);
            }
        }
        // offline, or no longer listed: the saved copy is better than nothing
        if (saved) return showLevel(saved);
        Notification::create("Quick Launch: level not found", NotificationIcon::Error)->show();
    }

    void loadLevelsFinished(CCArray* levels, char const*) override { finish(levels); }
    void loadLevelsFinished(CCArray* levels, char const*, int) override { finish(levels); }
    void loadLevelsFailed(char const*) override { finish(nullptr); }
    void loadLevelsFailed(char const*, int) override { finish(nullptr); }

public:
    void open(int id) {
        auto manager = GameLevelManager::get();
        // drop an earlier search that has not answered yet
        if (manager->m_levelManagerDelegate == this) manager->m_levelManagerDelegate = nullptr;
        // use the saved copy if it is complete, so progress is kept; some saved copies lack the name or creator
        auto saved = manager->getSavedLevel(id);
        if (saved && !saved->m_levelName.empty() && !saved->m_creatorName.empty()) return showLevel(saved);

        m_id = id;
        manager->m_levelManagerDelegate = this;
        manager->getOnlineLevels(GJSearchObject::create(SearchType::Search, std::to_string(id)));
    }
};

static LevelFetcher s_fetcher;

static bool s_menuReady = false;

// A request sent while the game is running: "level ID" or "profile ID" in a small file in the mods folder
static std::string s_kind;
static int s_id = 0;

static void readRequest() {
    std::error_code error;
    // Geode’s path type is not a std::filesystem::path, so convert it through its native string
    auto path = std::filesystem::path(dirs::getModsDir().native()) / "local.quicklaunch.request";
    auto written = std::filesystem::last_write_time(path, error);
    if (error) return;
    auto age = std::filesystem::file_time_type::clock::now() - written;

    std::string kind;
    int id = 0;
    {
        std::ifstream file(path);
        file >> kind >> id;
    }
    std::filesystem::remove(path, error); // removing it tells the app it was received
    if (age > std::chrono::seconds(30) || id <= 0 || (kind != "level" && kind != "profile")) return;

    s_kind = kind;
    s_id = id;
    if (PlayLayer::get() || LevelEditorLayer::get()) {
        Notification::create("Quick Launch: opens when you leave this level", NotificationIcon::Info)->show();
    }
}

class $modify(QuickLaunchScheduler, CCScheduler) {
    void update(float dt) {
        CCScheduler::update(dt);

        static float s_wait = 0.f;
        s_wait += dt;
        if (!s_menuReady || s_wait < .5f) return;
        s_wait = 0.f;

        readRequest();
        if (s_id <= 0 || !canOpen()) return;

        auto id = std::exchange(s_id, 0);
        if (s_kind == "level") s_fetcher.open(id);
        else ProfilePage::create(id, false)->show();
    }
};

class $modify(QuickLaunchMenu, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        s_menuReady = true;

        static bool s_done = false;
        if (!s_done) {
            s_done = true;
            // runs after the menu's transition has finished
            this->scheduleOnce(schedule_selector(QuickLaunchMenu::openTarget), 0.f);
        }
        return true;
    }

    void openTarget(float) {
        if (auto level = readTarget("level")) {
            s_fetcher.open(level);
        }
        else if (auto account = readTarget("profile")) {
            ProfilePage::create(account, false)->show();
        }
    }
};
