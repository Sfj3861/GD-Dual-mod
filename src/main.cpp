#include <Geode/Geode.hpp>

#ifdef GEODE_IS_ANDROID
#include <Geode/utils/AndroidEvent.hpp>
#include <Geode/cocos/CCDirector.h>
#include <Geode/cocos/platform/CCEGLView.h>
#include <unordered_map>
#include <vector>
#endif

using namespace geode::prelude;

// GD Dual is developed in phases. The global presentation split is not active
// yet. Touch adaptation is prepared at Geode's Android input-event boundary,
// before Cocos receives the pointer coordinates.

#ifdef GEODE_IS_ANDROID
namespace {
    // The renderer must explicitly enable this only after both split regions
    // are actually being presented. Keeping it false prevents changing normal
    // Geometry Dash input while the visual split is unavailable.
    bool g_splitPresentationActive = false;

    enum class TouchRegion : uint8_t {
        First,
        Second
    };

    // A pointer keeps the region where it began for its entire lifetime.
    // This prevents a finger crossing the divider from jumping to the other
    // logical copy halfway through a gesture.
    std::unordered_map<int, TouchRegion> g_touchRegions;

    bool touchAdaptationEnabled() {
        auto mod = Mod::get();
        return mod
            && mod->getSettingValue<bool>("activate")
            && mod->getSettingValue<bool>("adapt_controls")
            && g_splitPresentationActive;
    }

    void transformTouch(
        AndroidTouchInput::Data& touch,
        TouchRegion region,
        bool landscape,
        float width,
        float height
    ) {
        if (landscape) {
            const float half = width * 0.5f;
            touch.x = region == TouchRegion::First
                ? touch.x * 2.0f
                : (touch.x - half) * 2.0f;
        } else {
            const float half = height * 0.5f;
            // Android input coordinates are in view space (origin at top-left).
            touch.y = region == TouchRegion::First
                ? touch.y * 2.0f
                : (touch.y - half) * 2.0f;
        }
    }

    ListenerResult routeAndroidTouch(
        int64_t timestamp,
        int,
        int,
        AndroidRichInput input
    ) {
        auto* touchInput = std::get_if<AndroidTouchInput>(&input);
        if (!touchInput || !touchAdaptationEnabled()) {
            return ListenerResult::Propagate;
        }

        auto view = cocos2d::CCEGLView::sharedOpenGLView();
        if (!view) {
            return ListenerResult::Propagate;
        }

        const auto frame = view->getFrameSize();
        const float width = frame.width;
        const float height = frame.height;
        if (width <= 0.f || height <= 0.f) {
            return ListenerResult::Propagate;
        }

        const bool landscape = width >= height;
        const float divider = landscape ? width * 0.5f : height * 0.5f;
        const auto type = touchInput->type();
        auto touches = touchInput->touches();

        std::vector<int> ids;
        std::vector<float> xs;
        std::vector<float> ys;
        ids.reserve(touches.size());
        xs.reserve(touches.size());
        ys.reserve(touches.size());

        for (auto touch : touches) {
            auto it = g_touchRegions.find(touch.id);

            if (type == AndroidTouchInput::Type::Began || it == g_touchRegions.end()) {
                const float coordinate = landscape ? touch.x : touch.y;
                const auto region = coordinate < divider
                    ? TouchRegion::First
                    : TouchRegion::Second;
                it = g_touchRegions.insert_or_assign(touch.id, region).first;
            }

            transformTouch(touch, it->second, landscape, width, height);
            ids.push_back(touch.id);
            xs.push_back(touch.x);
            ys.push_back(touch.y);

            if (type == AndroidTouchInput::Type::Ended
                || type == AndroidTouchInput::Type::Cancelled) {
                g_touchRegions.erase(touch.id);
            }
        }

        const double seconds = static_cast<double>(timestamp) / 1'000'000'000.0;
        switch (type) {
            case AndroidTouchInput::Type::Began:
                view->handleTouchesBegin(
                    static_cast<int>(ids.size()), ids.data(), xs.data(), ys.data(), seconds
                );
                break;
            case AndroidTouchInput::Type::Moved:
                view->handleTouchesMove(
                    static_cast<int>(ids.size()), ids.data(), xs.data(), ys.data(), seconds
                );
                break;
            case AndroidTouchInput::Type::Ended:
                view->handleTouchesEnd(
                    static_cast<int>(ids.size()), ids.data(), xs.data(), ys.data(), seconds
                );
                break;
            case AndroidTouchInput::Type::Cancelled:
                view->handleTouchesCancel(
                    static_cast<int>(ids.size()), ids.data(), xs.data(), ys.data(), seconds
                );
                break;
        }

        // We dispatched the transformed event ourselves; prevent the original
        // untransformed Cocos event from being delivered a second time.
        return ListenerResult::Stop;
    }

    EventListener<AndroidRichInputEvent> g_androidTouchListener;
}
#endif

$on_mod(Loaded) {
#ifdef GEODE_IS_ANDROID
    g_androidTouchListener.bind(
        AndroidRichInputEvent().listen(routeAndroidTouch, Priority::VeryHigh)
    );
    log::info("GD Dual: Android touch phases are connected; adaptation waits for the split renderer.");
#else
    log::info("GD Dual loaded. Android touch adaptation is unavailable on this platform.");
#endif
}
