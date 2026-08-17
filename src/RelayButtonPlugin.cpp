#include <fpp-pch.h>

#include <ctime>
#include <mutex>
#include <string>
#include <strings.h>
#include <vector>

#include "fpphttp.h"
#include "common.h"
#include "settings.h"
#include "Plugin.h"
#include "Plugins.h"
#include "log.h"
#include "Timers.h"
#include "Player.h"
#include "commands/Commands.h"
#include "util/GPIOUtils.h"

// Momentary button (wired through FPP's own native GPIO Input Setup, which
// triggers the Command registered below) closes two independently configured
// relays, each for its own hold duration, logs each press with whatever song
// was playing, and exposes that state over a small JSON API for the plugin's
// dashboard.
class RelayButtonPlugin : public FPPPlugins::Plugin, public FPPPlugins::APIProviderPlugin {
public:
    struct RelayState {
        std::string timerName;
        std::string configuredPin;
        const PinCapabilities* pin = nullptr;
        bool on = false;
        long long offAtMs = 0;
    };

    // "true" asks FPP to watch config/plugin.fpp-plugin-RelayButton and call
    // settingChanged() below, so picking a new relay pin or hold duration in
    // the settings page takes effect without an fppd restart.
    RelayButtonPlugin() :
        FPPPlugins::Plugin("fpp-plugin-RelayButton", true) {
        relay1.timerName = "relaybutton-off-1";
        relay2.timerName = "relaybutton-off-2";
        // Flat file directly under media/plugindata, prefixed with the plugin
        // name - matches the real convention other installed plugins use
        // (e.g. fpp-after-hours-*), not a per-plugin subdirectory.
        dataFile = FPP_DIR_MEDIA("/plugindata/fpp-plugin-RelayButton-presses.json");
        loadState();
        applyRelayPinSettings();
        registerCommand();
    }
    virtual ~RelayButtonPlugin() {}

    // Registered with CommandManager, so it shows up as a selectable action
    // anywhere FPP dispatches Commands from - GPIO Input Setup in particular,
    // which is how the physical button reaches this plugin without any GPIO
    // polling code here at all.
    class TriggerCommand : public Command {
    public:
        TriggerCommand(RelayButtonPlugin* p) :
            Command("Relay Button Trigger"), plugin(p) {}
        virtual std::unique_ptr<Command::Result> run(const std::vector<std::string>& args) override {
            plugin->triggerPress();
            return std::make_unique<Command::Result>("Relay Button Triggered");
        }
        RelayButtonPlugin* plugin;
    };

    void registerCommand() {
        addOwnedCommand(new TriggerCommand(this));
    }
    // This Command subclass is declared here, so its vtable lives in this
    // plugin's .so and it holds a back-pointer to this plugin. Both are gone
    // once the plugin unloads, so it has to take the command back itself.
    void addOwnedCommand(Command* c) {
        myCommands.push_back(c);
        CommandManager::INSTANCE.addCommand(c);
    }
    void removeOwnedCommands() {
        for (Command* c : myCommands) {
            // removeCommand() only unregisters - CommandManager deletes whatever
            // is still in its registry at shutdown, so taking one back means
            // owning it again.
            CommandManager::INSTANCE.removeCommand(c);
            delete c;
        }
        myCommands.clear();
    }

    // Nothing here is asynchronous (the one-shot Timers callbacks either have
    // already fired or are cancelled below), so no readiness predicate needed.
    virtual std::function<bool()> shutdown() override {
        Timers::INSTANCE.stopPeriodicTimer(relay1.timerName);
        Timers::INSTANCE.stopPeriodicTimer(relay2.timerName);
        {
            std::lock_guard<std::mutex> lk(pinLock);
            releaseRelayLocked(relay1);
            releaseRelayLocked(relay2);
        }
        removeOwnedCommands();
        return nullptr;
    }

    // -------------------- settings --------------------
    int getHoldSeconds(int relayNum) const {
        std::string key = relayNum == 1 ? "Relay1HoldSeconds" : "Relay2HoldSeconds";
        std::string v = settings.count(key) ? settings.at(key) : "";
        int secs = v.empty() ? 5 : std::atoi(v.c_str());
        if (secs < 1)
            secs = 1;
        if (secs > 3600)
            secs = 3600;
        return secs;
    }
    std::string getRelayPinName(int relayNum) const {
        std::string key = relayNum == 1 ? "Relay1Pin" : "Relay2Pin";
        return settings.count(key) ? settings.at(key) : "";
    }

    // Caller must hold pinLock.
    void releaseRelayLocked(RelayState& relay) {
        turnRelayOffLocked(relay);
        if (relay.pin != nullptr) {
            relay.pin->releasePin();
            relay.pin = nullptr;
        }
    }

    void applyRelayPin(RelayState& relay, const std::string& newPin, const char* desc) {
        std::lock_guard<std::mutex> lk(pinLock);
        if (newPin == relay.configuredPin)
            return;
        releaseRelayLocked(relay);
        relay.configuredPin = newPin;
        if (!relay.configuredPin.empty()) {
            const PinCapabilities& pin = PinCapabilities::getPinByName(relay.configuredPin);
            pin.configPin("gpio", true, desc);
            // Relay board is active-low (LOW energizes/closes the relay), so
            // idle must hold the pin HIGH to keep the relay open.
            pin.setValue(true);
            relay.pin = &pin;
        }
    }
    void applyRelayPinSettings() {
        applyRelayPin(relay1, getRelayPinName(1), "RelayButton relay 1 output");
        applyRelayPin(relay2, getRelayPinName(2), "RelayButton relay 2 output");
    }

    // Called by FPP when config/plugin.fpp-plugin-RelayButton changes; the
    // base class has already updated settings[key] by the time this runs.
    virtual void settingChanged(const std::string& key, const std::string& value) override {
        if (key == "Relay1Pin") {
            LogInfo(VB_PLUGIN, "RelayButton: relay 1 pin changed to '%s'\n", value.c_str());
            applyRelayPin(relay1, value, "RelayButton relay 1 output");
        } else if (key == "Relay2Pin") {
            LogInfo(VB_PLUGIN, "RelayButton: relay 2 pin changed to '%s'\n", value.c_str());
            applyRelayPin(relay2, value, "RelayButton relay 2 output");
        }
    }

    // -------------------- core trigger logic --------------------
    // Caller must hold pinLock. Turns the relay on and (re-)arms its off-timer;
    // re-arming with the same timer name replaces any still-pending one, so a
    // press during an active hold extends it instead of stacking a second one.
    void armRelayLocked(RelayState& relay, int holdSecs, long long nowMs) {
        if (relay.pin == nullptr)
            return;
        relay.pin->setValue(false); // LOW energizes/closes the (active-low) relay
        relay.on = true;
        relay.offAtMs = nowMs + ((long long)holdSecs * 1000);
        RelayState* rp = &relay;
        Timers::INSTANCE.addTimer(relay.timerName, relay.offAtMs, [this, rp]() {
            std::lock_guard<std::mutex> lk(pinLock);
            turnRelayOffLocked(*rp);
        });
    }
    // Caller must hold pinLock.
    void turnRelayOffLocked(RelayState& relay) {
        if (relay.pin != nullptr) {
            relay.pin->setValue(true); // HIGH de-energizes/opens the (active-low) relay
        }
        relay.on = false;
        relay.offAtMs = 0;
    }

    // A press is always logged - the count/song/dashboard log reflect "the
    // button was pressed," which is true regardless of whether any relay
    // happens to be wired up yet. Only the actual GPIO toggle is conditional
    // on a relay having a configured pin.
    void triggerPress() {
        long long nowMs = GetTimeMS();
        bool anyRelayConfigured = false;
        {
            std::lock_guard<std::mutex> lk(pinLock);
            if (relay1.pin != nullptr) {
                armRelayLocked(relay1, getHoldSeconds(1), nowMs);
                anyRelayConfigured = true;
            }
            if (relay2.pin != nullptr) {
                armRelayLocked(relay2, getHoldSeconds(2), nowMs);
                anyRelayConfigured = true;
            }
        }

        Json::Value pl;
        Player::INSTANCE.GetCurrentStatus(pl);
        std::string sequence = pl["current_sequence"].asString();
        // Drop the .fseq extension - dashboard/email should show just the
        // sequence name, same as the "now playing" line on the dashboard.
        const std::string fseqExt = ".fseq";
        if (sequence.size() >= fseqExt.size() &&
            strcasecmp(sequence.c_str() + sequence.size() - fseqExt.size(), fseqExt.c_str()) == 0) {
            sequence.erase(sequence.size() - fseqExt.size());
        }

        {
            std::lock_guard<std::mutex> slk(stateLock);
            maybeClearLogLocked();
            lastSong = sequence;
            lastPressMs = nowMs;
            bumpTodayCountLocked();
            totalPresses++;
            recordPressLocked(nowMs, sequence);
            saveStateLocked();
        }

        if (!anyRelayConfigured) {
            LogWarn(VB_PLUGIN, "RelayButton: pressed (logged), but no relay pins configured - nothing to close\n");
            return;
        }

        LogInfo(VB_PLUGIN, "RelayButton: pressed, holding relay1=%ds relay2=%ds, sequence='%s'\n",
                getHoldSeconds(1), getHoldSeconds(2), sequence.c_str());
    }

    // -------------------- persisted state --------------------
    struct PressEntry {
        long long epochMs;
        std::string song;
    };

    static std::string dateStrForTime(std::time_t t) {
        struct tm local;
        localtime_r(&t, &local);
        char buf[16];
        snprintf(buf, sizeof(buf), "%04d-%02d-%02d", local.tm_year + 1900, local.tm_mon + 1, local.tm_mday);
        return buf;
    }
    std::string currentDateStr() const {
        return dateStrForTime(std::time(nullptr));
    }

    // The date of the most recent 12:30 AM boundary that has already passed -
    // e.g. at 00:45 that's today; at 00:10 (before today's 12:30 AM) it's
    // still yesterday's boundary.
    std::string logClearBoundaryDateStr() const {
        std::time_t now = std::time(nullptr);
        struct tm local;
        localtime_r(&now, &local);
        if (local.tm_hour > 0 || local.tm_min >= 30) {
            return dateStrForTime(now);
        }
        return dateStrForTime(now - 24 * 3600);
    }
    // Caller must hold stateLock. Clears the press log once per day, the
    // first time it's touched after that day's 12:30 AM boundary - not tied
    // to the same midnight rollover the today-count uses. Returns true if it
    // just cleared, so callers only persist to disk when something changed.
    bool maybeClearLogLocked() {
        std::string boundary = logClearBoundaryDateStr();
        if (boundary != logClearedDate) {
            logClearedDate = boundary;
            recentPresses.clear();
            return true;
        }
        return false;
    }

    // Caller must hold stateLock.
    void bumpTodayCountLocked() {
        std::string today = currentDateStr();
        if (today != statsDate) {
            statsDate = today;
            todayCount = 0;
        }
        todayCount++;
    }
    // Caller must hold stateLock. Dashboard only shows the last 20, so no
    // point retaining more than that between daily clears.
    void recordPressLocked(long long epochMs, const std::string& song) {
        recentPresses.push_back({ epochMs, song });
        while (recentPresses.size() > 20) {
            recentPresses.erase(recentPresses.begin());
        }
    }

    void loadState() {
        std::lock_guard<std::mutex> slk(stateLock);
        Json::Value root;
        if (FileExists(dataFile) && LoadJsonFromFile(dataFile, root)) {
            statsDate = root.get("date", "").asString();
            todayCount = root.get("count", 0).asInt();
            totalPresses = root.get("totalPresses", (Json::Int64)0).asInt64();
            lastSong = root.get("lastSong", "").asString();
            lastPressMs = root.get("lastPressMs", (Json::Int64)0).asInt64();
            logClearedDate = root.get("logClearedDate", "").asString();
            const Json::Value& arr = root["recent"];
            for (const auto& e : arr) {
                recentPresses.push_back({ e.get("epochMs", (Json::Int64)0).asInt64(),
                                           e.get("song", "").asString() });
            }
        }
        std::string today = currentDateStr();
        if (statsDate != today) {
            statsDate = today;
            todayCount = 0;
        }
        if (maybeClearLogLocked()) {
            saveStateLocked();
        }
    }
    // Caller must hold stateLock.
    void saveStateLocked() {
        Json::Value root;
        root["date"] = statsDate;
        root["count"] = todayCount;
        root["totalPresses"] = (Json::Int64)totalPresses;
        root["lastSong"] = lastSong;
        root["lastPressMs"] = (Json::Int64)lastPressMs;
        root["logClearedDate"] = logClearedDate;
        Json::Value arr(Json::arrayValue);
        for (auto& e : recentPresses) {
            Json::Value j;
            j["epochMs"] = (Json::Int64)e.epochMs;
            j["song"] = e.song;
            arr.append(j);
        }
        root["recent"] = arr;
        SaveJsonToFile(root, dataFile);
    }

    // -------------------- HTTP API --------------------
    // Reached by the dashboard at /api/plugin-apis/RelayButton... (FPP maps
    // registerPluginApi() paths under that prefix).
    Json::Value relayJson(const RelayState& relay, int relayNum) {
        Json::Value j;
        j["on"] = relay.on;
        j["offAtEpochMs"] = (Json::Int64)relay.offAtMs;
        j["pin"] = relay.configuredPin;
        j["holdSeconds"] = getHoldSeconds(relayNum);
        return j;
    }
    void handleStatus(const HttpRequestPtr& req, HttpCallback&& callback) {
        (void)req;
        Json::Value j;
        {
            std::lock_guard<std::mutex> lk(pinLock);
            j["relay1"] = relayJson(relay1, 1);
            j["relay2"] = relayJson(relay2, 2);
        }
        {
            std::lock_guard<std::mutex> slk(stateLock);
            if (maybeClearLogLocked()) {
                saveStateLocked();
            }
            j["todayCount"] = todayCount;
            j["totalPresses"] = (Json::Int64)totalPresses;
            j["lastSong"] = lastSong;
            j["lastPressAtEpochMs"] = (Json::Int64)lastPressMs;
            Json::Value arr(Json::arrayValue);
            for (auto it = recentPresses.rbegin(); it != recentPresses.rend(); ++it) {
                Json::Value e;
                e["epochMs"] = (Json::Int64)it->epochMs;
                e["song"] = it->song;
                arr.append(e);
            }
            j["recentPresses"] = arr;
        }
        callback(drogon::HttpResponse::newHttpJsonResponse(j));
    }
    void handleTestPress(const HttpRequestPtr& req, HttpCallback&& callback) {
        (void)req;
        triggerPress();
        callback(makeStringResponse("OK", 200));
    }
    void handleResetTotal(const HttpRequestPtr& req, HttpCallback&& callback) {
        (void)req;
        {
            std::lock_guard<std::mutex> slk(stateLock);
            totalPresses = 0;
            saveStateLocked();
        }
        callback(makeStringResponse("OK", 200));
    }
    void handlePins(const HttpRequestPtr& req, HttpCallback&& callback) {
        (void)req;
        Json::Value arr(Json::arrayValue);
        for (auto& n : PinCapabilities::getPinNames()) {
            arr.append(n);
        }
        callback(drogon::HttpResponse::newHttpJsonResponse(arr));
    }

    void registerApis() override {
        // Registered through FPP rather than drogon::app() directly: drogon has
        // no route removal, so a handler registered straight with it could
        // never be withdrawn and would pin this plugin in memory.
        FPPPlugins::registerPluginApi(
            "/RelayButtonStatus",
            [this](const HttpRequestPtr& req, HttpCallback&& callback) {
                handleStatus(req, std::move(callback));
            },
            { drogon::Get });
        FPPPlugins::registerPluginApi(
            "/RelayButtonTestPress",
            [this](const HttpRequestPtr& req, HttpCallback&& callback) {
                handleTestPress(req, std::move(callback));
            },
            { drogon::Post });
        FPPPlugins::registerPluginApi(
            "/RelayButtonPins",
            [this](const HttpRequestPtr& req, HttpCallback&& callback) {
                handlePins(req, std::move(callback));
            },
            { drogon::Get });
        FPPPlugins::registerPluginApi(
            "/RelayButtonResetTotal",
            [this](const HttpRequestPtr& req, HttpCallback&& callback) {
                handleResetTotal(req, std::move(callback));
            },
            { drogon::Post });
    }
    void unregisterApis() override {
        // unregisterPluginApi() does not return until no request is inside the
        // handler and the handler itself has been destroyed.
        FPPPlugins::unregisterPluginApi("/RelayButtonStatus");
        FPPPlugins::unregisterPluginApi("/RelayButtonTestPress");
        FPPPlugins::unregisterPluginApi("/RelayButtonPins");
        FPPPlugins::unregisterPluginApi("/RelayButtonResetTotal");
    }

    std::string dataFile;

    RelayState relay1;
    RelayState relay2;
    std::mutex pinLock;

    std::mutex stateLock;
    std::string statsDate;
    int todayCount = 0;
    long long totalPresses = 0; // all-time, persisted, never reset by day rollover
    std::string lastSong;
    long long lastPressMs = 0;
    std::string logClearedDate; // date of the last 12:30 AM boundary the press log was cleared for
    std::vector<PressEntry> recentPresses;

    std::vector<Command*> myCommands;
};

// Safe to dlclose() on unload: no drogon client objects, no CurlManager
// requests, no epoll descriptors of our own. Both Timers::INSTANCE entries are
// cancelled by name in shutdown() before it returns, the routes go through
// registerPluginApi(), and the one command is withdrawn and deleted there too.
FPP_PLUGIN_SUPPORTS_UNLOAD()

extern "C" {
FPPPlugins::Plugin* createPlugin() {
    return new RelayButtonPlugin();
}
}
