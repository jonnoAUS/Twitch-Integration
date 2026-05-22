#pragma once

#include <Geode/Geode.hpp>
#include <Geode/loader/SettingV3.hpp>

namespace twint {

    // generic button
    class TwActionBtnSetting : public geode::SettingV3 {
    public:
        std::string m_action;
        std::string m_btnText = "Run"; // fallback

        static geode::Result<std::shared_ptr<geode::SettingV3>> parse(
			std::string const& key,
			std::string const& modID,
			matjson::Value const& json
		);

        bool load(matjson::Value const& json) override;
		bool save(matjson::Value& json) const override;
		bool isDefaultValue() const override;
		void reset() override;

        geode::SettingNodeV3* createNode(float width) override;
    };

    class TwActionBtnNode : public geode::SettingNodeV3 {
    public:
        static TwActionBtnNode* create(std::shared_ptr<TwActionBtnSetting> setting, float width);

        bool hasUncommittedChanges() const override;
        bool hasNonDefaultValue() const override;

        std::shared_ptr<TwActionBtnSetting> getSetting() const;
    private:
        ButtonSprite* m_btnSprite = nullptr;
		CCMenuItemSpriteExtra* m_btn = nullptr;

		bool init(std::shared_ptr<TwActionBtnSetting> setting, float width);
		void updateState(CCNode* invoker) override;
		void onButton(CCObject*);

		void onCommit() override;
		void onResetToDefault() override;
    };

    // just displays if user is connected or not
    class TwStatusLabelSetting : public geode::SettingV3 {
    public:
        static geode::Result<std::shared_ptr<geode::SettingV3>> parse(
            std::string const& key,
            std::string const& modID,
            matjson::Value const& json
        );

        bool save(matjson::Value&) const override;
        bool load(matjson::Value const&) override;
        bool isDefaultValue() const override;
        void reset() override;

        geode::SettingNodeV3* createNode(float width) override;
    };

    class TwStatusLabelNode : public geode::SettingNodeV3 {
    public:
        static TwStatusLabelNode* create(std::shared_ptr<TwStatusLabelSetting> setting, float width);

        bool hasUncommittedChanges() const override;
        bool hasNonDefaultValue() const override;

    private:
        cocos2d::CCLabelBMFont* m_label = nullptr;

        bool init(std::shared_ptr<TwStatusLabelSetting> setting, float width);
        void updateState(CCNode* invoker) override;

        void onCommit() override;
        void onResetToDefault() override;

        void refreshLabel();
    };

} // namespace twint