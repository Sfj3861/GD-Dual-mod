#pragma once

#include <cstddef>
#include <string_view>
#include <vector>

namespace gddual {

enum class ObjectKind : unsigned char {
    Solid,
    Hazard,
};

struct LevelObject {
    int id = 0;
    float x = 0.f;
    float y = 0.f;
    float width = 30.f;
    float height = 30.f;
    ObjectKind kind = ObjectKind::Solid;
};

struct SimulationConfig {
    float runSpeed = 311.f;
    float gravity = 2700.f;
    float jumpVelocity = 900.f;
    float groundCenterY = 120.f;
    float playerSize = 30.f;
    float endX = 0.f;
};

struct SimulationSnapshot {
    float playerX = 0.f;
    float playerY = 0.f;
    float velocityY = 0.f;
    float cameraX = 0.f;
    float elapsed = 0.f;
    float progress = 0.f;
    bool grounded = true;
    bool dead = false;
    bool completed = false;
};

/// A deliberately isolated, deterministic gameplay state.
/// It does not read or write PlayLayer, PlayerObject, GameManager, or global
/// Geometry Dash gameplay state.
class SecondarySimulation {
public:
    bool load(std::string_view decodedLevel, SimulationConfig config = {});
    void reset();
    void setJumpHeld(bool held);
    void update(float dt);

    const SimulationSnapshot& snapshot() const { return m_state; }
    const std::vector<LevelObject>& objects() const { return m_objects; }
    bool isLoaded() const { return m_loaded; }

private:
    bool parseLevel(std::string_view data);
    void fixedUpdate(float dt);
    bool overlaps(const LevelObject& object) const;

    SimulationConfig m_config;
    SimulationSnapshot m_state;
    std::vector<LevelObject> m_objects;
    float m_accumulator = 0.f;
    float m_levelEndX = 3000.f;
    bool m_jumpHeld = false;
    bool m_jumpQueued = false;
    bool m_loaded = false;
};

/// Owns two completely separate simulation states and broadcasts only input.
/// Death, completion, clocks, positions, and cameras remain independent.
class DualSimulationPair {
public:
    bool load(std::string_view firstLevel, std::string_view secondLevel,
              SimulationConfig firstConfig = {},
              SimulationConfig secondConfig = {});

    void setJumpHeld(bool held);
    void update(float dt);
    void reset();

    SecondarySimulation& first() { return m_first; }
    SecondarySimulation& second() { return m_second; }
    const SecondarySimulation& first() const { return m_first; }
    const SecondarySimulation& second() const { return m_second; }

    bool isLoaded() const { return m_first.isLoaded() && m_second.isLoaded(); }

private:
    SecondarySimulation m_first;
    SecondarySimulation m_second;
};

} // namespace gddual
