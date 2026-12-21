#pragma once
#include "maze.hpp"
#include <cstdint>
#include <vector>

namespace mb {

enum class ControlMode : int { TiltPD=0, ImpulseAutopilot=1 };

struct PhysicsParams {
    float gravity{9.81f};              // m/s^2
    float ballRadius{0.22f};           // m
    float ballMass{0.40f};             // kg
    float restitution{0.24f};          // dimensionless [0,1]
    float staticFriction{0.52f};        // Coulomb
    float kineticFriction{0.36f};       // Coulomb
    float rollingFriction{0.012f};      // rolling resistance coefficient
    float linearDrag{0.045f};           // kg/s
    float quadraticDrag{0.018f};        // kg/m
    float maxSpeed{10.0f};              // m/s safety clamp
    float maxOmega{75.0f};              // rad/s safety clamp
    float contactSlop{0.0025f};         // m
    float baumgarte{0.18f};             // correction fraction per step
    float maxTiltRad{0.22f};            // 12.6 deg
    float tiltKp{18.0f};                // s^-2
    float tiltKd{7.5f};                 // s^-1
    float desiredPlanarAccel{2.8f};     // m/s^2
    float fixedDt{1.0f/480.0f};         // s
};

struct BallState {
    Vec3 p{};
    Vec3 v{};
    Quat q{};
    Vec3 omega{};
    int checkpointPathIndex{0};
    bool grounded{false};
    bool rolling{false};
    float impactVisual{0.f};
};

struct PhysicsStats {
    uint64_t steps{};
    uint64_t wallImpacts{};
    uint64_t groundContacts{};
    uint64_t teleports{};
    uint64_t ccdIterations{};
    float maxPenetration{};
    float maxSpeed{};
    float maxSlip{};
    float energyInitial{};
    float energyCurrent{};
    float energyDissipatedEstimate{};
    bool finite{true};
};

struct DynamicEvents {
    float trapAngle{0.f};               // rad
    float trapOmega{0.f};               // rad/s
    float trapTarget{0.f};              // rad
    float pendulumAngle{0.65f};          // rad
    float pendulumOmega{0.f};            // rad/s
    float trampolineCooldown{0.f};
    float teleportFlash{0.f};
};

struct BoardState {
    float pitch{0.f};                   // rad around Y
    float roll{0.f};                    // rad around X
    float pitchVel{0.f};                // rad/s
    float rollVel{0.f};                 // rad/s
};

class PhysicsWorld {
public:
    PhysicsParams params{};
    BallState ball{};
    BoardState board{};
    DynamicEvents events{};
    PhysicsStats stats{};
    ControlMode mode{ControlMode::TiltPD};
    int pathCursor{1};
    float simTime{0.f};
    float activeTime{0.f};
    bool goalReached{false};
    bool trapdoorArmed{false};
    bool trapdoorConsumed{false};

    void reset(const Maze& maze,ControlMode control);
    void step(const Maze& maze,float dt,bool activeMotion);
    Vec3 pendulumBob(const Maze& maze) const;
    bool trapdoorOpen() const { return events.trapAngle>0.58f; }
    float kineticEnergy() const;
    float potentialEnergy(const Maze& maze) const;

private:
    std::vector<Vec3> warmImpulse_;
    Vec3 checkpoint_{0,0,0};
    int pendulumCell_{-1};
    bool falling_{false};
    float inverseMass_{2.5f};
    float inverseInertia_{1.f};

    void updateAutopilot(const Maze& maze,float dt,bool activeMotion);
    void updateDynamicEvents(const Maze& maze,float dt,bool activeMotion);
    void applyExternalForces(const Maze& maze,float dt,bool activeMotion);
    void integrateWithCCD(const Maze& maze,float dt);
    void solveGround(const Maze& maze,float dt);
    void solvePendulum(const Maze& maze,float dt);
    void handleTileEvents(const Maze& maze,float dt);
    void teleportToCheckpoint(const Maze& maze);
    void guardFinite(const Maze& maze);
};

}
