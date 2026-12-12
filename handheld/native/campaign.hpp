#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace bw {

enum class ObjectKind { checkpoint, exit, coin, gem, fallingPlatform, spring, enemy, decor, powerup, tutorial, ladder, barrelSpawner, flight, windCrystal };

struct Object {
    ObjectKind kind;
    std::uint32_t id;
    float x, y;
    float parameter = 0, secondary = 0;
    std::string_view name{}, alternate{};
};

struct Terrain { float x, y, w, h; bool plank, decorative; };
struct StageData {
    int id, tile, width, height, par;
    float spawnX, spawnY;
    std::string_view title, intro;
    std::span<const Terrain> terrain;
    std::span<const Object> objects;
};

struct Snapshot {
    int stageId = 1;
    std::uint32_t checkpoint = 0;
    int lives = 3, hearts = 3, coins = 0, score = 0, deaths = 0;
    std::uint32_t ticks = 0;
    std::vector<std::uint32_t> collected, defeated;
};

struct Input { float horizontal = 0; bool jump = false, jumpHeld = false, dash = false; float vertical = 0; };

struct Channel;
struct Spark { float x,y,vx,vy; int age; };

struct Entity {
    Object object;
    float x, y;
    int timer = 0;
    bool removed = false;
    int hits = 0;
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
    enum class Cue { jump, flap, dash, hurt, coin, gem, checkpoint, stomp, life, crack, magic, defeat };

    explicit Campaign(const Snapshot& saved = {});
    void step(Input input);
    void continueDelivery();
    std::string_view hint(bool gamepad) const;
    bool saveRequested() const { return needsSave; }
    void acknowledgeSave() { needsSave = false; progressChanged = false; }
    bool dashing() const { return dashTime > 0; }
    bool dashReady() const { return dashCooldown == 0; }
    bool protectedNow() const { return invulnerability > 0; }
    bool hasShield() const { return shield; }
    int priorityTicks() const { return priority; }
    int magnetTicks() const { return magnet; }
    int tripleTicks() const { return triple; }
    int comboStreak() const { return comboTimer ? combo : 0; }
    int swiftTicks() const { return swift; }
    const Channel* channel() const { return wind; }
    bool waitingAtGate() const { return blocked; }
    bool isClimbing() const { return ladder != nullptr; }

    const StageData& stage;
    Courier courier;
    Snapshot progress;
    Status status = Status::playing;
    std::vector<Entity> entities;
    std::vector<RollingBarrel> barrels;
    std::vector<Cue> cues;
    std::vector<Spark> sparks;

private:
    const Channel* wind = nullptr;
    int swift = 0, flapWait = 0;
    bool blocked = false;
    void fly(Input);
    void respawn();
    void move();
    void interact(Input input, float lastY);
    void hurt(float x);
    void loseLife();
    void defeat(Entity& entity);
    bool climb(Input input);
    void rollBarrels(Input input);

    int coyote = 0, jumpBuffer = 0, dashBuffer = 0, flapCooldown = 0, dashCooldown = 0, dashTime = 0;
    int invulnerability = 0, priority = 0, triple = 0, magnet = 0, combo = 0, comboTimer = 0, dropTime = 0;
    int hintTimer = 0;
    const Object* activeHint = nullptr;
    const Object* ladder = nullptr;
    bool progressChanged = false;
    bool shield = false, needsSave = false, waitForLadderRelease = false;
};

}
