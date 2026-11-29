#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/Popup.hpp>
#include <cstdlib>
#include <vector>
#include <string>

using namespace geode::prelude;

struct DisplayConfig {
    int targetGroupID = 1;
    std::string targetSource = "https://example.com";
    bool isVirtualBoxVM = false;
};

// Global config shared between Editor setup and Level playback
static std::vector<DisplayConfig> g_configuredDisplays;

// Popup UI to configure the HTTPS Trigger or VirtualBox VM Trigger in the Editor
class WebVMConfigPopup : public geode::Popup<> {
protected:
    TextInput* m_groupInput = nullptr;
    TextInput* m_sourceInput = nullptr;
    CCMenuItemToggler* m_vmToggle = nullptr;

    bool setup() override {
        this->setTitle("HTTPS / VirtualBox VM Trigger");

        auto winSize = m_mainLayer->getContentSize();

        m_groupInput = TextInput::create(180.f, "Target Group ID (e.g. 1)");
        m_groupInput->setPosition({winSize.width / 2, winSize.height - 65.f});
        m_groupInput->setCommonFilter(CommonFilter::Uint);
        m_mainLayer->addChild(m_groupInput);

        m_sourceInput = TextInput::create(260.f, "https://... or VirtualBox VM Name");
        m_sourceInput->setPosition({winSize.width / 2, winSize.height - 110.f});
        m_mainLayer->addChild(m_sourceInput);

        auto toggleLabel = CCLabelBMFont::create("VirtualBox VM Mode (Off = HTTPS):", "bigFont.fnt");
        toggleLabel->setScale(0.35f);
        toggleLabel->setPosition({winSize.width / 2 - 20.f, winSize.height - 150.f});
        m_mainLayer->addChild(toggleLabel);

        m_vmToggle = CCMenuItemToggler::createWithStandardSprites(this, nullptr, 0.7f);
        auto toggleMenu = CCMenu::createWithItem(m_vmToggle);
        toggleMenu->setPosition({winSize.width / 2 + 115.f, winSize.height - 150.f});
        m_mainLayer->addChild(toggleMenu);

        auto saveBtn = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Bind Trigger", "goldFont.fnt", "GJ_button_01.png", 0.8f),
            this,
            menu_selector(WebVMConfigPopup::onSave)
        );
        auto btnMenu = CCMenu::createWithItem(saveBtn);
        btnMenu->setPosition({winSize.width / 2, 35.f});
        m_mainLayer->addChild(btnMenu);

        return true;
    }

    void onSave(CCObject*) {
        int groupID = numFromString<int>(m_groupInput->getString()).unwrapOr(1);
        std::string source = m_sourceInput->getString();
        bool isVM = m_vmToggle->isToggled();

        if (source.empty()) {
            FLAlertLayer::create("Error", "Enter an HTTPS URL or a VirtualBox VM name.", "OK")->show();
            return;
        }

        g_configuredDisplays.push_back({groupID, source, isVM});
        FLAlertLayer::create(
            "Bound!",
            fmt::format("Bound {} ({}) to Group {}", isVM ? "VirtualBox VM" : "HTTPS Browser", source, groupID),
            "OK"
        )->show();
        this->onClose(nullptr);
    }

public:
    static WebVMConfigPopup* create() {
        auto ret = new WebVMConfigPopup();
        if (ret && ret->initAnchored(340.f, 220.f)) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

// Adds a button inside the Geometry Dash Level Editor to configure HTTPS/VM triggers
class $modify(WebVMEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        auto spr = ButtonSprite::create("VM/Web", "goldFont.fnt", "GJ_button_04.png", 0.6f);
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(WebVMEditorUI::onOpenWebVM));

        auto menu = CCMenu::createWithItem(btn);
        menu->setPosition({50.f, 160.f});
        this->addChild(menu, 100);

        return true;
    }

    void onOpenWebVM(CCObject*) {
        WebVMConfigPopup::create()->show();
    }
};

// Spawns the display texture on the target object & launches VirtualBox VM when level starts
class $modify(WebVMPlayLayer, GJBaseGameLayer) {
    struct ActiveScreen {
        CCTexture2D* texture = nullptr;
        CCSprite* sprite = nullptr;
        DisplayConfig config;
        float timer = 0.f;
    };

    struct Fields {
        std::vector<ActiveScreen> screens;
    };

    void setupLevelStart(LevelSettingsObject* settings) {
        GJBaseGameLayer::setupLevelStart(settings);

        for (auto const& cfg : g_configuredDisplays) {
            auto objs = this->getGroup(cfg.targetGroupID);
            if (!objs || objs->count() == 0) continue;

            auto targetObj = static_cast<CCNode*>(objs->objectAtIndex(0));

            // Launch VirtualBox VM headless if VM trigger is active
            if (cfg.isVirtualBoxVM) {
                std::string cmd = fmt::format("VBoxManage startvm \"{}\" --type headless", cfg.targetSource);
                std::system(cmd.c_str());
            }

            // Create a 640x360 dynamic RGBA texture attached to the GD object
            int w = 640, h = 360;
            std::vector<uint8_t> pixels(w * h * 4, 30);
            auto tex = new CCTexture2D();
            tex->initWithData(pixels.data(), kCCTexture2DPixelFormat_RGBA8888, w, h, CCSize(w, h));
            tex->autorelease();

            auto sprite = CCSprite::createWithTexture(tex);
            sprite->setPosition(targetObj->getPosition());
            this->m_objectLayer->addChild(sprite, 100);

            m_fields->screens.push_back({tex, sprite, cfg, 0.f});
        }
    }

    void update(float dt) override {
        GJBaseGameLayer::update(dt);

        // Keeps screen sprites locked to their moving GD Group objects
        for (auto& screen : m_fields->screens) {
            auto objs = this->getGroup(screen.config.targetGroupID);
            if (objs && objs->count() > 0 && screen.sprite) {
                auto targetObj = static_cast<CCNode*>(objs->objectAtIndex(0));
                screen.sprite->setPosition(targetObj->getPosition());
                screen.sprite->setRotation(targetObj->getRotation());
                screen.sprite->setScale(targetObj->getScale());
            }
        }
    }
};
