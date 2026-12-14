#include "SecondarySimulation.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <string_view>

namespace gddual {
namespace {

constexpr float kFixedStep = 1.f / 120.f;
constexpr float kHalfPlayer = 15.f;

bool readNumber(std::string_view value, float& output) {
    std::string copy(value);
    char* end = nullptr;
    output = std::strtof(copy.c_str(), &end);
    return end != copy.c_str() && *end == '\\0' && std::isfinite(output);
}

bool readInt(std::string_view value, int& output) {
    float parsed = 0.f;
    if (!readNumber(value, parsed)) return false;
    output = static_cast<int>(parsed);
    return true;
}

} // namespace

bool SecondarySimulation::load(std::string_view decodedLevel,
                               SimulationConfig config) {
    m_config = config;
    m_objects.clear();
    m_state = {};
    m_accumulator = 0.f;
    m_jumpHeld = false;
    m_jumpQueued = false;
    m_loaded = false;

    if (!parseLevel(decodedLevel)) return false;

    m_levelEndX = m_config.endX > 0.f ? m_config.endX : m_levelEndX;
    if (m_config.endX <= 0.f) {
        float furthest = 0.f;
        for (const auto& object : m_objects)
            furthest = std::max(furthest, object.x + object.width * .5f);
        m_levelEndX = std::max(3000.f, furthest + 600.f);
    }

    m_loaded = true;
    reset();
    return true;
}

bool SecondarySimulation::parseLevel(std::string_view data) {
    // Geometry Dash object strings are comma-separated key/value pairs,
    // with semicolons separating objects. This parser expects the decoded
    // (not base64/zlib-compressed) object string.
    std::size_t objectStart = 0;
    while (objectStart < data.size()) {
        const auto objectEnd = data.find(';', objectStart);
        const auto objectText = data.substr(
            objectStart,
            objectEnd == std::string_view::npos
                ? data.size() - objectStart
                : objectEnd - objectStart
        );

        int objectID = 0;
        float x = 0.f;
        float y = 0.f;
        bool hasID = false;
        bool hasX = false;
        bool hasY = false;

        std::size_t tokenStart = 0;
        int key = 0;
        bool expectValue = false;
        while (tokenStart <= objectText.size()) {
            const auto tokenEnd = objectText.find(',', tokenStart);
            const auto token = objectText.substr(
                tokenStart,
                tokenEnd == std::string_view::npos
                    ? objectText.size() - tokenStart
                    : tokenEnd - tokenStart
            );

            if (!expectValue) {
                expectValue = readInt(token, key);
            } else {
                float value = 0.f;
                if (readNumber(token, value)) {
                    if (key == 1) { objectID = static_cast<int>(value); hasID = true; }
                    else if (key == 2) { x = value; hasX = true; }
                    else if (key == 3) { y = value; hasY = true; }
                }
                expectValue = false;
            }

            if (tokenEnd == std::string_view::npos) break;
            tokenStart = tokenEnd + 1;
        }

        if (hasID && hasX && hasY) {
            ObjectKind kind;
            bool supported = true;
            switch (objectID) {
                case 1: kind = ObjectKind::Solid; break; // standard block
                case 8: case 39: case 88:
                    kind = ObjectKind::Hazard; break; // spike / saw family
                default: supported = false; break;
            }

            if (supported) {
                m_objects.push_back(LevelObject{
                    objectID, x, y, 30.f, 30.f, kind
                });
            }
        }

        if (objectEnd == std::string_view::npos) break;
        objectStart = objectEnd + 1;
    }

    // An empty but valid layout is useful for exercising the independent
    // runner. Unsupported objects are intentionally ignored in this prototype.
    return !data.empty();
}

void SecondarySimulation::reset() {
    m_state = {};
    m_state.playerX = 30.f;
    m_state.playerY = m_config.groundCenterY;
    m_state.grounded = true;
    m_accumulator = 0.f;
    m_jumpQueued = false;
}

void SecondarySimulation::setJumpHeld(bool held) {
    if (held && !m_jumpHeld) m_jumpQueued = true;
    m_jumpHeld = held;
}

void SecondarySimulation::update(float dt) {
    if (!m_loaded || m_state.dead || m_state.completed || dt <= 0.f) return;

    // Avoid a huge catch-up step after a pause/background transition.
    m_accumulator += std::min(dt, .05f);
    while (m_accumulator >= kFixedStep) {
        fixedUpdate(kFixedStep);
        m_accumulator -= kFixedStep;
        if (m_state.dead || m_state.completed) break;
    }
}

void SecondarySimulation::fixedUpdate(float dt) {
    const float previousY = m_state.playerY;
    const float half = m_config.playerSize * .5f;

    m_state.elapsed += dt;
    m_state.playerX += m_config.runSpeed * dt;

    if (m_state.grounded && (m_jumpQueued || m_jumpHeld)) {
        m_state.velocityY = m_config.jumpVelocity;
        m_state.grounded = false;
    }
    m_jumpQueued = false;

    m_state.velocityY -= m_config.gravity * dt;
    m_state.playerY += m_state.velocityY * dt;

    const float ground = m_config.groundCenterY;
    if (m_state.playerY <= ground) {
        m_state.playerY = ground;
        m_state.velocityY = 0.f;
        m_state.grounded = true;
    } else {
        m_state.grounded = false;
    }

    for (const auto& object : m_objects) {
        if (!overlaps(object)) continue;

        if (object.kind == ObjectKind::Hazard) {
            m_state.dead = true;
            break;
        }

        const float objectTop = object.y + object.height * .5f;
        const float previousBottom = previousY - half;
        const float currentBottom = m_state.playerY - half;
        const bool descending = m_state.velocityY <= 0.f;
        if (descending && previousBottom >= objectTop &&
            currentBottom <= objectTop) {
            m_state.playerY = objectTop + half;
            m_state.velocityY = 0.f;
            m_state.grounded = true;
        } else {
            // Side/underside contact with a solid block ends this prototype run.
            m_state.dead = true;
            break;
        }
    }

    m_state.cameraX = std::max(0.f, m_state.playerX - 120.f);
    m_state.progress = std::clamp(
        m_state.playerX / std::max(1.f, m_levelEndX), 0.f, 1.f
    );
    if (!m_state.dead && m_state.playerX >= m_levelEndX) {
        m_state.completed = true;
        m_state.progress = 1.f;
    }
}

bool SecondarySimulation::overlaps(const LevelObject& object) const {
    const float half = m_config.playerSize * .5f;
    const float leftA = m_state.playerX - half;
    const float rightA = m_state.playerX + half;
    const float bottomA = m_state.playerY - half;
    const float topA = m_state.playerY + half;
    const float leftB = object.x - object.width * .5f;
    const float rightB = object.x + object.width * .5f;
    const float bottomB = object.y - object.height * .5f;
    const float topB = object.y + object.height * .5f;

    return rightA > leftB && leftA < rightB &&
           topA > bottomB && bottomA < topB;
}

bool DualSimulationPair::load(std::string_view firstLevel,
                              std::string_view secondLevel,
                              SimulationConfig firstConfig,
                              SimulationConfig secondConfig) {
    const bool firstLoaded = m_first.load(firstLevel, firstConfig);
    const bool secondLoaded = m_second.load(secondLevel, secondConfig);
    return firstLoaded && secondLoaded;
}

void DualSimulationPair::setJumpHeld(bool held) {
    m_first.setJumpHeld(held);
    m_second.setJumpHeld(held);
}

void DualSimulationPair::update(float dt) {
    // Both are advanced once, but each owns all of its simulation data.
    m_first.update(dt);
    m_second.update(dt);
}

void DualSimulationPair::reset() {
    m_first.reset();
    m_second.reset();
}

} // namespace gddual
