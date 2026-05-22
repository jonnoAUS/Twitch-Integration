#include "TwAlertLayer.hpp"
#include <Geode/binding/FMODAudioEngine.hpp>
#include <Geode/binding/PlayLayer.hpp>

using namespace geode::prelude;

namespace twint {

    static constexpr int kAlertLayerTag = 0x6767;
    static constexpr int kAlertLayerZ = 80;
    static constexpr float kCardW = 252.0f;
    static constexpr float kCardH = 76.0f;

    static bool isSub(TwKind kind) { return kind == TwKind::Sub || kind == TwKind::Resub || kind == TwKind::GiftSub; }

    // is this layer a play layer?
    static bool hasPlayLayer(CCNode* node) {
        if (!node) return false;
        if (typeinfo_cast<PlayLayer*>(node)) return true;

        auto children = node->getChildren();
        if (!children) return false;

        // is it present?
        for (unsigned int i = 0; i < children->count(); ++i) {
            auto child = static_cast<CCNode*>(children->objectAtIndex(i));
            if (hasPlayLayer(child)) return true; // yes
        }

        // otherwise its not
        return false;
    }

    static std::string getTitle(TwEvent const& ev) {
        switch (ev.kind) {
            case TwKind::Sub: return "TWITCH SUB";
			case TwKind::Resub: return "TWITCH RESUB";
			case TwKind::GiftSub: return "GIFT SUB";
			case TwKind::Cheer: return "BITS";
        }
        
        return "TWITCH"; // shouldnt reach
    }

    // messages ont  supprted yet.
    // will implement later with a web socket (ixwebsocket)
    static std::string makeEventMessage(TwEvent const& ev) {
        switch (ev.kind) {
            case TwKind::Sub: return ev.user + " subscribed!";
            case TwKind::Resub:
                // more than a month
                if (ev.months > 0) return ev.user + " resubbed for " + std::to_string(ev.months) + " months!";
                // shouldnt happen
                return ev.user + " resubbed!";
            case TwKind::GiftSub:
                // more than 1 sub
                if (ev.gifts > 1) return ev.user + " gifted " + std::to_string(ev.gifts) + " subs!";
                // otherwise its 1
                return ev.user + " gifted a sub!";
            case TwKind::Cheer:
                // cash
                if (!ev.amount.empty()) return ev.user + " cheered " + ev.amount + "!";
                // bits
                if (ev.bits > 0) return ev.user + " cheered " + std::to_string(ev.bits) + " bits!";
                // shouldnt happen
                return ev.user + " cheered!";
        }

        return ev.user;
    }

    TwAlertBus& TwAlertBus::get() {
		static TwAlertBus bus;
		return bus;
	}

    void TwAlertBus::push(TwEvent const& event) {
        std::lock_guard lock(m_mutex);

        auto maxQueue = static_cast<size_t>(Mod::get()->getSettingValue<int64_t>("max-alert-queue"));
        // dont go negative
        if (maxQueue < 1) maxQueue = 1;

        // drop oldest events
        while (m_items.size() >= maxQueue) m_items.pop_front();

        m_items.push_back(event);
    }

    void TwAlertBus::pushTest() {
		TwEvent ev;
		ev.kind = TwKind::Resub;
		ev.user = "TestViewer";
		ev.months = 7;
		ev.message = "this is so hot";

		push(ev);
		TwAlertLayer::installIntoCurrentScene();
	}

    std::optional<TwEvent> TwAlertBus::take() {
        std::lock_guard lock(m_mutex);

        if (m_items.empty()) return std::nullopt;

        // pop from front so events display in order
        auto ev = m_items.front();
        m_items.pop_front();
        return ev;
    }

    TwAlertCard* TwAlertCard::create(TwEvent event, bool showSubMessage) {
		auto ret = new TwAlertCard();

		if (ret && ret->init(std::move(event), showSubMessage)) {
			ret->autorelease();
			return ret;
		}
		CC_SAFE_DELETE(ret);
		return nullptr;
	}

    bool TwAlertCard::init(TwEvent event, bool showSubMessage) {
        if (!CCNode::init()) return false;

        m_event = std::move(event);

        setContentSize({ kCardW, kCardH });

        // border
        auto border = CCScale9Sprite::create("GJ_square01.png");
        border->setContentSize({ kCardW + 6.0f, kCardH + 6.0f });
        border->setOpacity(90);
        border->setColor(ccc3(145, 70, 255));
        border->setPosition({ 0.0f, 0.0f });
        addChild(border);

        // bg
        auto bg = CCScale9Sprite::create("GJ_square05.png");
        bg->setContentSize({ kCardW, kCardH });
        bg->setOpacity(240);
        bg->setColor(ccc3(31, 23, 44));
        bg->setPosition({ 0.0f, 0.0f });
        addChild(bg);

        // tag
        // "TWITCH SUB", "BITS"
        auto tag = CCLabelBMFont::create(getTitle(m_event).c_str(), "goldFont.fnt");
        tag->setAnchorPoint({ 0.0f, 0.5f });
        tag->setScale(0.36f);
        tag->setPosition({ -kCardW / 2 + 15.0f, 23.0f });
        addChild(tag);

        // event message
        auto evMsg = CCLabelBMFont::create(makeEventMessage(m_event).c_str(), "bigFont.fnt");
        evMsg->setAnchorPoint({ 0.0f, 0.5f });
        evMsg->setScale(0.43f);
        evMsg->setPosition({ -kCardW / 2 + 15.0f, 2.0f });
        evMsg->limitLabelWidth(kCardW - 32.0f, 0.43f, 0.18f);
        addChild(evMsg);

        // should event msg render?
        auto showMsg = !m_event.message.empty();
        // no
        if (isSub(m_event.kind) && !showSubMessage) showMsg = false;

        // sub message
        auto msg = CCLabelBMFont::create(m_event.message.c_str(), "chatFont.fnt");
        msg->setAnchorPoint({ 0.0f, 0.5f });
        msg->setScale(0.45f);
        msg->setOpacity(215);
        msg->setPosition({ -kCardW / 2 + 15.0f, -22.0f });
        msg->limitLabelWidth(kCardW - 32.0f, 0.45f, 0.18f);
        addChild(msg);

        // icon
        auto icon = CCSprite::createWithSpriteFrameName("accountBtn_friends_001.png");
        icon->setScale(0.52f);
        icon->setOpacity(175);
        icon->setPosition({ kCardW / 2 - 24.0f, 22.0f });
        addChild(icon);

        return true;
    }

    void TwAlertCard::removeMe() {
		removeFromParentAndCleanup(true);
	}

    TwAlertLayer* TwAlertLayer::create() {
		auto ret = new TwAlertLayer();

		if (ret && ret->init()) {
			ret->autorelease();
			return ret;
		}
		CC_SAFE_DELETE(ret);
		return nullptr;
	}

    bool TwAlertLayer::init() {
		if (!CCNode::init()) return false;

        setTag(kAlertLayerTag);
        setID("twitch-alert-layer"_spr);

        schedule(schedule_selector(TwAlertLayer::tick), 0.10f);

        return true;
    }

    void TwAlertLayer::installIntoCurrentScene() {
        auto scene = CCDirector::sharedDirector()->getRunningScene();
        if (!scene) return;

        // stop event popup from being above everyitng else
        if (auto old = scene->getChildByTag(kAlertLayerTag)) {
            old->setZOrder(kAlertLayerZ);
            return;
        }

        // wait for scene
        auto layer = TwAlertLayer::create();
        if (!layer) return;

        auto win = CCDirector::sharedDirector()->getWinSize();

        layer->setContentSize(win);
        layer->setAnchorPoint({ 0.0f, 0.0f });
        layer->setPosition({ 0.f, 0.0f });

        scene->addChild(layer, kAlertLayerZ);
    }

    bool TwAlertLayer::isGameplayScene() const {
		auto scene = CCDirector::sharedDirector()->getRunningScene();
		return hasPlayLayer(scene);
	}

    void TwAlertLayer::tick(float) {
        // one card at a time
        if (m_active && !m_active->getParent()) m_active = nullptr;
        if (m_active) return;

        auto event = TwAlertBus::get().take();
        if (!event) return; // empty

        // dont show old popup after level quit
        if (isGameplayScene() && !Mod::get()->getSettingValue<bool>("show-in-gameplay")) {
            return;
        }

        showEvent(*event);
    }

    void TwAlertLayer::showEvent(TwEvent event) {
		auto showSubMessage = Mod::get()->getSettingValue<bool>("show-sub-messages");

        auto card = TwAlertCard::create(std::move(event), showSubMessage);
        if (!card) return;

        auto win = CCDirector::sharedDirector()->getWinSize();
        auto scale = static_cast<float>(Mod::get()->getSettingValue<double>("alert-scale"));
		auto duration = static_cast<float>(Mod::get()->getSettingValue<double>("alert-duration"));
		auto yOffset = static_cast<float>(Mod::get()->getSettingValue<double>("alert-y-offset"));

        card->setScale(scale);

        auto target = ccp(
            win.width - ((kCardW * scale) / 2) - 12.0f,
            win.height - ((kCardH * scale) / 2) - 10.0f - yOffset
        );

        auto start = ccp(
            win.width + ((kCardW * scale) / 2) + 24.0f,
            target.y
        );

        auto exit = ccp(
            win.width + ((kCardW * scale) / 2) + 24.0f,
            target.y
        );

        card->setPosition(start);
        addChild(card, 20);

        m_active = card;

        // sound when event plays
        if (Mod::get()->getSettingValue<bool>("play-alert-sound")) {
			FMODAudioEngine::sharedEngine()->playEffect("achievement_01.ogg");
		}

        // animation
        card->runAction(CCSequence::create(
            CCEaseBackOut::create(CCMoveTo::create(0.26f, target)),
            CCDelayTime::create(duration), // how long to show for
            CCEaseIn::create(CCMoveTo::create(0.20f, exit), 2.0f),
            CCCallFunc::create(this, callfunc_selector(TwAlertLayer::alertFinished)), // remove alert
            nullptr
        ));
    }

    void TwAlertLayer::alertFinished() {
        auto card = m_active;
        m_active = nullptr;

        if (card) card->removeFromParentAndCleanup(true);
    }

} // namespace twint