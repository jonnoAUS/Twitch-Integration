#pragma once

#include <Geode/Geode.hpp>
#include <deque>
#include <mutex>
#include <optional>
#include <string>

namespace twint {

    enum class TwKind {
        Sub,
        Resub,
        GiftSub,
        Cheer
    };

    struct TwEvent {
        TwKind kind = TwKind::Sub;

        std::string user;
		std::string message;
		std::string amount;

		int months = 0;
		int gifts = 0;
		int bits = 0;
    };

    class TwAlertBus {
    public:
        static TwAlertBus& get();

		void push(TwEvent const& event);
		void pushTest();
		std::optional<TwEvent> take(); // remove event
    private:
        std::mutex m_mutex;
        std::deque<TwEvent> m_items;
    };

    class TwAlertCard : public cocos2d::CCNode {
    public:
        static TwAlertCard* create(TwEvent event, bool showSubMessage);

		bool init(TwEvent event, bool showSubMessage);
		void removeMe(); // remove card
    private:
        TwEvent m_event;
    };

    class TwAlertLayer : public cocos2d::CCNode {
    public:
        static TwAlertLayer* create();
		static void installIntoCurrentScene(); // probably will make this a setting instead of applying to every scene

		bool init() override;
		void tick(float dt);
    private:
        bool isGameplayScene() const; // PlayLayer
		void showEvent(TwEvent event);
        void alertFinished();

		TwAlertCard* m_active = nullptr;
    };

} // namespace twint