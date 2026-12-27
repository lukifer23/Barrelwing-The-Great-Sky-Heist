#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace bw {

enum class ObjectKind {
    checkpoint, exit, coin, gem, fallingPlatform, spring, enemy, decor, powerup, tutorial,
    ladder, barrelSpawner, flight, windCrystal, mover, conveyor, lever, gate, steam, lightning,
    updraft, spikes, boss, letter
};
enum class Route { trail, climb, descent, post };
struct Chapter {
    std::string_view name;
    unsigned tint, light;
    std::string_view weather;
    bool grove;
};

struct Object {
    ObjectKind kind;
    std::uint32_t id;
    float x, y;
    float parameter = 0, secondary = 0;
    std::string_view name{}, alternate{};
    float speed = 0;
};

struct Channel;
struct Terrain { float x, y, w, h; bool plank, decorative; bool metal = false; };
struct StageData {
    int id, tile, width, height, par;
    float spawnX, spawnY;
    std::string_view title, intro;
    std::span<const Terrain> terrain;
    std::span<const Object> objects;
    std::span<const Channel> channels;
    int chapter;
    Route route;
    std::string_view district, theme, arrival;
    int bossPhase;
    std::string_view delivery;
    int resident = -1;
    std::string_view greeting{};
    int baronHearts() const { return bossPhase ? 3 + chapter / 5 : 0; }
};

struct Boosts {
    bool shield = false;
    int swift = 0, coat = 0, priority = 0, triple = 0, magnet = 0;
    bool operator==(const Boosts&) const = default;
};

struct Snapshot {
    int stageId = 1;
    std::uint32_t checkpoint = 0;
    int lives = 3, hearts = 3, coins = 0, score = 0, deaths = 0;
    std::uint32_t ticks = 0;
    std::vector<std::uint32_t> collected, defeated;
    int bossHits = 0, damage = 0;
    Boosts boosts;
};

struct Input { float horizontal = 0; bool jump = false, jumpHeld = false, dash = false; float vertical = 0; };

struct Spark { float x,y,vx,vy; int age; };

struct Entity {
    Object object;
    float x, y;
    int timer = 0;
    bool removed = false;
    int hits = 0;
    int hitDelay = 0;
    // Committed dash direction and altitude for diving and lane enemies.
    float targetY = 0, targetX = 0;
    int facing = -1;
    float previousY = 0;
    static constexpr int chargeTicks = 36;
    static constexpr int recoveryTicks = 6;
    float chargeSpeed() const { return object.name == "drake" ? 5.3f : 3.8f; }
    float chargeY(float steps) const;
};

enum class WeatherPhase { idle, warning, active };
WeatherPhase weatherPhase(const Object& hazard, std::uint32_t tick);
float weatherHeight(const Object& hazard);

struct Baron {
    enum class State { dormant, approach, warning, attack, open, retreat, defeated };
    enum class Attack { sweep, flame, volley };
    State state = State::dormant;
    Attack attack = Attack::sweep;
    int timer = 0, cycle = 0, facing = -1, maxHp = 0;
    float home = 0, floor = 0, x = 0, y = 0;
    bool active() const { return state != State::dormant && state != State::defeated; }
    bool vulnerable() const { return state == State::open; }
};

struct Courier {
    float x = 0, y = 0, vx = 0, vy = 0;
    int facing = 1, flaps = 2;
    bool grounded = false;
};

struct RollingBarrel {
    float x, y, vx, vy = 0;
    int age = 0;
    std::string_view variant;
    bool removed = false;
    int nextBounce = 56;
};

class Campaign {
public:
    enum class Status { playing, cleared, gameOver };
    enum class GateHint { clear, rise, dip };
    enum class Cue {
        jump, flap, dash, hurt, coin, gem, checkpoint, stomp, life, crack, magic, defeat, unlock, letter,
        block, delivery, warning, cursor, confirm, land
    };

    explicit Campaign(const Snapshot& saved = {});
    void step(Input input);
    Snapshot continuation() const;
    void continueDelivery();
    std::string_view hint(bool gamepad) const;
    bool saveRequested() const { return needsSave; }
    void acknowledgeSave() { needsSave = false; progressChanged = false; }
    bool dashing() const { return dashTime > 0; }
    bool dashReady() const { return dashCooldown == 0; }
    bool protectedNow() const { return invulnerability > 0; }
    bool hasShield() const { return progress.boosts.shield; }
    int priorityTicks() const { return progress.boosts.priority; }
    int magnetTicks() const { return progress.boosts.magnet; }
    int tripleTicks() const { return progress.boosts.triple; }
    int comboStreak() const { return comboTimer ? combo : 0; }
    int swiftTicks() const { return progress.boosts.swift; }
    int coatTicks() const { return progress.boosts.coat; }
    int lettersLeft() const { return letters; }
    unsigned gemMask() const;
    bool exitReady() const { return !letters && progress.bossHits >= baron.maxHp; }
    const Channel* channel() const { return wind; }
    GateHint gateHint() const { return blocked; }
    bool blockedShot(float x, float y, float radius = 4) const;
    bool waitingAtGate() const { return blocked != GateHint::clear; }
    bool isClimbing() const { return ladder != nullptr; }
    const Object* currentLadder() const { return ladder; }

    const StageData& stage;
    Courier courier;
    Snapshot progress;
    Status status = Status::playing;
    std::vector<Entity> entities;
    std::vector<RollingBarrel> barrels;
    struct Event {
        Cue cue;
        float x, y;
    };
    std::vector<Event> cues;
    bool heard(Cue what) const {
        for (const auto& event : cues) if (event.cue == what) return true;
        return false;
    }
    std::string_view pickup;
    std::vector<Spark> sparks;
    Baron baron;

private:
    const Channel* wind = nullptr;
    // The entity list is stable. Keep indices so copying a simulation for
    // a replay doesn't leave references to another run's closed shutters.
    std::vector<std::size_t> shutters;
    int flapWait = 0;
    GateHint blocked = GateHint::clear;
    // Effects stay at the contact point even after a fast dash or a remote
    // hit. A cue without a separate actor originates at Pip's feet.
    void emit(Cue cue) { emit(cue, courier.x, courier.y); }
    void emit(Cue cue, float x, float y) { cues.push_back({cue, x, y}); }
    void fly(Input);
    void respawn();
    void move();
    void updatePlatforms();
    void updateEnemy(Entity&, Input, float lastY);
    void updateBaron(Input, float lastY);
    void openGate(std::string_view name);
    void interact(Input input, float lastY);
    void hurt(float x);
    void loseLife();
    void defeat(Entity& entity);
    bool climb(Input input);
    void rollBarrels(Input input);

    int coyote = 0, jumpBuffer = 0, dashBuffer = 0, flapCooldown = 0, dashCooldown = 0, dashTime = 0;
    int invulnerability = 0, combo = 0, comboTimer = 0, dropTime = 0;
    int hintTimer = 0, letters = 0;
    float carryX = 0;
    std::string_view keyboardHint, padHint;
    const Object* ladder = nullptr;
    bool progressChanged = false;
    bool needsSave = false, waitForLadderRelease = false, variableJump = false;
};

}
