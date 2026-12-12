#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <fstream>
#include <vector>
#include <chrono>
#include <filesystem>

using namespace geode::prelude;

struct MacroInput {
    int frame;
    bool down;
    int button;
    bool player2;
};

static bool g_recording = false;
static int g_frame = 0;
static std::vector<MacroInput> g_inputs;

class $modify(GJBaseGameLayer) {
    void processCommands(float dt) {
        GJBaseGameLayer::processCommands(dt);
        if (g_recording && PlayLayer::get()) g_frame++;
    }

    void handleButton(bool down, int button, bool isPlayer1) {
        if (g_recording && PlayLayer::get()) {
            g_inputs.push_back({g_frame, down, button, !isPlayer1});
        }
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
    }
};

class $modify(PlayLayer) {
    void resetLevel() {
        PlayLayer::resetLevel();
        if (g_recording) {
            g_frame = 0;
            g_inputs.clear();
        }
    }
};

class $modify(MacroPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto win = CCDirector::sharedDirector()->getWinSize();
        auto menu = CCMenu::create();

        auto recSpr = ButtonSprite::create(g_recording ? "Stop Rec" : "Record");
        auto recBtn = CCMenuItemSpriteExtra::create(
            recSpr, this, menu_selector(MacroPauseLayer::onRecord));
        auto expSpr = ButtonSprite::create("Export");
        auto expBtn = CCMenuItemSpriteExtra::create(
            expSpr, this, menu_selector(MacroPauseLayer::onExport));

        menu->addChild(recBtn);
        menu->addChild(expBtn);
        menu->alignItemsHorizontallyWithPadding(10.f);
        menu->setPosition({win.width / 2, 40.f});
        this->addChild(menu);
    }

    void onRecord(CCObject*) {
        g_recording = !g_recording;
        if (g_recording) {
            g_frame = 0;
            g_inputs.clear();
            Notification::create("Recording started", NotificationIcon::Success)->show();
            this->onRestart(nullptr);
        } else {
            Notification::create("Recording stopped", NotificationIcon::Info)->show();
            this->onResume(nullptr);
        }
    }

    void onExport(CCObject*) {
        if (g_inputs.empty()) {
            Notification::create("No inputs recorded", NotificationIcon::Warning)->show();
            return;
        }
        auto dir = Mod::get()->getSaveDir() / "macros";
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        auto stamp = std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
        auto path = dir / ("macro_" + std::to_string(stamp) + ".json");

        std::ofstream f(path);
        f << "{\n  \"tps\": 240,\n  \"inputs\": [\n";
        for (size_t i = 0; i < g_inputs.size(); i++) {
            auto& in = g_inputs[i];
            f << "    {\"frame\": " << in.frame
              << ", \"down\": " << (in.down ? "true" : "false")
              << ", \"button\": " << in.button
              << ", \"player2\": " << (in.player2 ? "true" : "false") << "}"
              << (i + 1 < g_inputs.size() ? "," : "") << "\n";
        }
        f << "  ]\n}\n";
        f.close();

        Notification::create("Macro exported", NotificationIcon::Success)->show();
        log::info("Macro saved to {}", geode::utils::string::pathToString(path));
    }
};
