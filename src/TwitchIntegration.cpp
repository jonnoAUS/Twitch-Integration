#include <Geode/Geode.hpp>
#include "TwAlertLayer.hpp"
#include "TwTwitchClient.hpp"

using namespace geode::prelude;

namespace twint {

    // twitch sync
    class TwMainClock : public CCObject {
    public:
        void tick(float dt) {
            TwTwitchClient::get().tick(dt);
            TwAlertLayer::installIntoCurrentScene();
        }
    };

    static TwMainClock* g_clock = nullptr;

} // namespace twint

$on_mod(Loaded) {
    using namespace twint;

    TwTwitchClient::get().boot();

    if (!g_clock) {
        g_clock = new TwMainClock();

        CCDirector::sharedDirector()->getScheduler()->scheduleSelector(
            schedule_selector(TwMainClock::tick),
            g_clock,
            0.25f, // 0.25s
            false
        );
    }
}