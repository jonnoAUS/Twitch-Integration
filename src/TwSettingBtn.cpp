#include "TwSettingBtn.hpp"
#include "TwTwitchClient.hpp"
#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/CCMenuItemSpriteExtra.hpp>
#include <Geode/binding/FLAlertLayer.hpp>
#include <Geode/loader/Mod.hpp>

using namespace geode::prelude;

namespace twint {

    Result<std::shared_ptr<SettingV3>> TwActionBtnSetting::parse(
        std::string const& key,
		std::string const& modID,
		matjson::Value const& json
    ) {
        auto res = std::make_shared<TwActionBtnSetting>();
        auto root = checkJson(json, "TwActionBtnSetting");

        res->init(key, modID, root);
        res->parseNameAndDescription(root);
        res->parseEnableIf(root);

        // mod.json
        // not correct way but makes future custom easier
        root.has("action").into(res->m_action);
        root.has("btn-text").into(res->m_btnText);

        root.checkUnknownKeys();

        return root.ok(std::static_pointer_cast<SettingV3>(res));
    }

    bool TwActionBtnSetting::save(matjson::Value&) const { return true; }
    bool TwActionBtnSetting::load(matjson::Value const&) { return true; }
    bool TwActionBtnSetting::isDefaultValue() const { return true; }
    void TwActionBtnSetting::reset() {}

    SettingNodeV3* TwActionBtnSetting::createNode(float width) {
        return TwActionBtnNode::create(
            std::static_pointer_cast<TwActionBtnSetting>(shared_from_this()), // pass to UI
            width
        );
    }

    bool TwActionBtnNode::init(std::shared_ptr<TwActionBtnSetting> setting, float width) {
        if (!SettingNodeV3::init(setting, width)) return false;

        auto text = setting->m_btnText;

        m_btnSprite = ButtonSprite::create(text.c_str(), "goldFont.fnt", "GJ_button_01.png", 0.8f);
        m_btnSprite->setScale(0.5f);
        m_btn = CCMenuItemSpriteExtra::create(
            m_btnSprite,
            this,
            menu_selector(TwActionBtnNode::onButton)
        );

        this->getButtonMenu()->addChildAtPosition(m_btn, Anchor::Center);
        this->getButtonMenu()->setContentWidth(86.0f);
        this->getButtonMenu()->updateLayout();

        // refresh
        this->updateState(nullptr);

        return true;
    }

    void TwActionBtnNode::updateState(CCNode* invoker) {
        SettingNodeV3::updateState(invoker);

        auto enabled = this->getSetting()->shouldEnable();

        m_btn->setEnabled(enabled);

        // tint both label and bg together
        m_btnSprite->setCascadeColorEnabled(true);
        m_btnSprite->setCascadeOpacityEnabled(true);
        m_btnSprite->setOpacity(enabled ? 255 : 155);
        m_btnSprite->setColor(enabled ? ccWHITE : ccGRAY);
    }

    void TwActionBtnNode::onButton(CCObject*) {
        auto action = getSetting()->m_action;

        // connect
        if (action == "connect") {
            TwTwitchClient::get().startLogin();
            return;
        }

        // disconnect
        if (action == "disconnect") {
            TwTwitchClient::get().disconnect(true); // forget tokens
            return;
        }

        // test
        if (action == "test-alert") {
            TwTwitchClient::get().testAlert();
            return;
        }

        // shouldnt happen
        // i am retarded tho so
        FLAlertLayer::create(
            "Twitch Integration",
            fmt::format("Unknown Twitch settings action: <cr>{}</c>", action).c_str(),
            "OK"
        )->show();
    }

    void TwActionBtnNode::onCommit() {}
    void TwActionBtnNode::onResetToDefault() {}
    bool TwActionBtnNode::hasUncommittedChanges() const { return false; }
    bool TwActionBtnNode::hasNonDefaultValue() const { return false; }

    TwActionBtnNode* TwActionBtnNode::create(std::shared_ptr<TwActionBtnSetting> setting, float width) {
        auto ret = new TwActionBtnNode();

        if (ret && ret->init(setting, width)) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }

    std::shared_ptr<TwActionBtnSetting> TwActionBtnNode::getSetting() const {
		return std::static_pointer_cast<TwActionBtnSetting>(SettingNodeV3::getSetting());
	}

    Result<std::shared_ptr<SettingV3>> TwStatusLabelSetting::parse(
        std::string const& key,
        std::string const& modID,
        matjson::Value const& json
    ) {
        auto res = std::make_shared<TwStatusLabelSetting>();
        auto root = checkJson(json, "TwStatusLabelSetting");

        res->init(key, modID, root);
        res->parseNameAndDescription(root);
        res->parseEnableIf(root);

        root.checkUnknownKeys();

        return root.ok(std::static_pointer_cast<SettingV3>(res));
    }

    bool TwStatusLabelSetting::save(matjson::Value&) const { return true; }
    bool TwStatusLabelSetting::load(matjson::Value const&) { return true; }
    bool TwStatusLabelSetting::isDefaultValue() const { return true; }
    void TwStatusLabelSetting::reset() {}

    SettingNodeV3* TwStatusLabelSetting::createNode(float width) {
        return TwStatusLabelNode::create(
            std::static_pointer_cast<TwStatusLabelSetting>(shared_from_this()), // pass to UI
            width
        );
    }

    bool TwStatusLabelNode::init(std::shared_ptr<TwStatusLabelSetting> setting, float width) {
        if (!SettingNodeV3::init(setting, width)) return false;

        // placeholder
        m_label = CCLabelBMFont::create("...", "goldFont.fnt");
        m_label->setScale(0.45f);
        m_label->setAnchorPoint({ 0.5f, 0.5f });

        this->getButtonMenu()->addChildAtPosition(m_label, Anchor::Center);
        this->getButtonMenu()->setContentWidth(160.0f);
        this->getButtonMenu()->updateLayout();

        refreshLabel();
        this->updateState(nullptr); // refresh

        return true;
    }

    void TwStatusLabelNode::refreshLabel() {
        if (!m_label) return;

        auto& client = TwTwitchClient::get();

        if (client.isConnected()) {
            auto const& name = client.broadcasterName();

            auto text = name.empty()
                ? std::string("Connected (loading...)") // placeholder
                : fmt::format("Connected as {}", name);

            m_label->setString(text.c_str());
            m_label->setColor(ccc3(0, 255, 0)); // green
        } else {
            m_label->setString("Not connected");
            m_label->setColor(ccc3(220, 110, 110)); // red
        }

        m_label->limitLabelWidth(150.0f, 0.45f, 0.22f);
    }

    void TwStatusLabelNode::updateState(CCNode* invoker) {
        SettingNodeV3::updateState(invoker);

        refreshLabel();

        if (m_label) {
            auto enabled = this->getSetting()->shouldEnable();
            m_label->setOpacity(enabled ? 255 : 140);
        }
    }

    void TwStatusLabelNode::onCommit() {}
    void TwStatusLabelNode::onResetToDefault() {}
    bool TwStatusLabelNode::hasUncommittedChanges() const { return false; }
    bool TwStatusLabelNode::hasNonDefaultValue() const { return false; }

    TwStatusLabelNode* TwStatusLabelNode::create(std::shared_ptr<TwStatusLabelSetting> setting, float width) {
        auto ret = new TwStatusLabelNode();

        if (ret && ret->init(setting, width)) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }

} // namespace twint

// custom buttons register
$on_mod(Loaded) {
    (void)Mod::get()->registerCustomSettingType(
        "tw-action-btn",
        &twint::TwActionBtnSetting::parse
    );
    (void)Mod::get()->registerCustomSettingType(
        "tw-status-label",
        &twint::TwStatusLabelSetting::parse
    );
}