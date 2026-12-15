#include "SecondaryRenderBridge.hpp"

#include <Geode/Geode.hpp>

#include <algorithm>
#include <cmath>

using namespace cocos2d;

namespace gddual {
namespace {

DualSimulationPair s_pair;
class SecondaryRenderNode;

SecondaryRenderNode* s_renderer = nullptr;
bool s_installed = false;

ccColor4F color(float r, float g, float b, float a = 1.f) {
    return {r, g, b, a};
}

class SecondaryRenderNode final : public CCNode {
public:
    static SecondaryRenderNode* create() {
        auto node = new SecondaryRenderNode();
        if (node && node->init()) {
            node->autorelease();
            return node;
        }
        CC_SAFE_DELETE(node);
        return nullptr;
    }

    bool init() override {
        if (!CCNode::init()) return false;
        m_draw = CCDrawNode::create();
        if (!m_draw) return false;
        addChild(m_draw, 0);
        scheduleUpdate();
        setVisible(false);
        return true;
    }

    void update(float dt) override {
        if (!s_pair.isLoaded()) {
            setVisible(false);
            return;
        }

        // Both isolated states advance exactly once per frame. The renderer
        // reads the clone's snapshot; it never visits or copies PlayLayer.
        s_pair.update(dt);
        setVisible(true);
        rebuild();
    }

private:
    void rebuild() {
        if (!m_draw) return;
        m_draw->clear();

        auto director = CCDirector::sharedDirector();
        if (!director) return;
        const auto size = director->getWinSize();
        if (size.width <= 0.f || size.height <= 0.f) return;

        const auto& simulation = s_pair.second();
        const auto& state = simulation.snapshot();
        if (!simulation.isLoaded()) return;

        const float scalePercent =
            std::clamp(Mod::get()->getSettingValue<int>("clone_scale"), 10, 150);
        const float scale = scalePercent / 100.f;
        setScale(scale);
        setPosition((size.width * (1.f - scale)) * .5f,
                    (size.height * (1.f - scale)) * .5f);

        // A translucent backdrop distinguishes the secondary viewport without
        // invoking the original scene or creating a framebuffer mirror.
        m_draw->drawRect(
            CCRect(0.f, 0.f, size.width, size.height),
            color(.025f, .035f, .055f, .32f),
            1.f,
            color(.35f, .55f, .8f, .85f),
            BorderAlignment::Inside
        );

        const float centerX = size.width * .5f;
        const float groundY = size.height * .32f;
        const float cameraX = state.cameraX;

        // Draw only the supported geometry currently represented by
        // SecondarySimulation. Unsupported GD objects remain intentionally
        // absent rather than being rendered as misleading placeholders.
        for (const auto& object : simulation.objects()) {
            const float x = centerX + object.x - cameraX;
            const float y = groundY + object.y - 120.f;
            const float halfW = object.width * .5f;
            const float halfH = object.height * .5f;
            if (x + halfW < 0.f || x - halfW > size.width ||
                y + halfH < 0.f || y - halfH > size.height) {
                continue;
            }

            const auto fill = object.kind == ObjectKind::Hazard
                ? color(.9f, .16f, .2f, .95f)
                : color(.62f, .68f, .76f, .95f);
            const auto outline = object.kind == ObjectKind::Hazard
                ? color(1.f, .55f, .35f, 1.f)
                : color(.88f, .92f, 1.f, 1.f);

            m_draw->drawRect(
                CCRect(x - halfW, y - halfH, object.width, object.height),
                fill, 1.f, outline, BorderAlignment::Inside
            );
        }

        // The clone player is drawn from its own simulated position and
        // camera, not from the original PlayLayer player sprite.
        const float playerX = centerX + state.playerX - cameraX;
        const float playerY = groundY + state.playerY - 120.f;
        const float radius = 15.f;
        m_draw->drawDot(
            ccp(playerX, playerY), radius,
            state.dead ? color(.95f, .22f, .2f, 1.f)
                       : state.completed ? color(.2f, .9f, .55f, 1.f)
                                         : color(.95f, .95f, 1.f, 1.f)
        );

        // A small state indicator makes independent death/completion visible.
        if (state.dead || state.completed) {
            const auto statusColor = state.dead
                ? color(.95f, .16f, .18f, .95f)
                : color(.15f, .85f, .45f, .95f);
            m_draw->drawRect(
                CCRect(12.f, size.height - 28.f, 110.f, 16.f),
                statusColor, 0.f, statusColor, BorderAlignment::Inside
            );
        }
    }

    CCDrawNode* m_draw = nullptr;
};

} // namespace

bool SecondaryRenderBridge::install() {
    if (s_installed && s_renderer) return true;

    auto director = CCDirector::sharedDirector();
    if (!director) return false;

    // The notification node is visited after the active scene, so this
    // overlay can persist across scene transitions without calling drawScene
    // twice or recursively visiting the running scene.
    auto overlay = director->getNotificationNode();
    if (!overlay) {
        overlay = CCNode::create();
        if (!overlay) return false;
        director->setNotificationNode(overlay);
    }

    s_renderer = SecondaryRenderNode::create();
    if (!s_renderer) return false;
    overlay->addChild(s_renderer, 10000);
    s_installed = true;
    return true;
}

bool SecondaryRenderBridge::loadDecodedLevels(
    std::string_view originalLevel, std::string_view cloneLevel
) {
    if (!install()) return false;
    const bool loaded = s_pair.load(originalLevel, cloneLevel);
    if (s_renderer) s_renderer->setVisible(loaded);
    return loaded;
}

void SecondaryRenderBridge::setJumpHeld(bool held) {
    s_pair.setJumpHeld(held);
}

void SecondaryRenderBridge::reset() {
    s_pair.reset();
}

bool SecondaryRenderBridge::isReady() {
    return s_installed && s_renderer && s_pair.isLoaded();
}

} // namespace gddual
