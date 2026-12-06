#include "raylib.h"
#include "raymath.h"

#include <vector>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <cmath>
#include <deque>
#include <algorithm>

static const int   GRID_W = 64;
static const int   GRID_H = 48;
static       float CELL   = 14.0f;
static       float HUD_W  = 300.0f;

static       int   LOGICAL_W = 0;
static       int   LOGICAL_H = 0;

static       int   WIN_W   = 0;
static       int   WIN_H   = 0;

static const int   MIN_WIN_W = 480;
static const int   MIN_WIN_H = 360;
static       int   INIT_WIN_W = -1;
static       int   INIT_WIN_H = -1;

static Font g_font;

static void DrawTextRu(const char *text, int x, int y, int fontSize, Color color) {
    DrawTextEx(g_font, text, { (float)x, (float)y }, (float)fontSize, 1.0f, color);
}

static int MeasureTextRu(const char *text, int fontSize) {
    return (int)MeasureTextEx(g_font, text, (float)fontSize, 1.0f).x;
}

static float LerpF(float a, float b, float t) { return a + (b - a) * t; }

static unsigned int g_seed = 12345u;
static float Rand01() {
    g_seed = g_seed * 1664525u + 1013904223u;
    return (g_seed & 0x00FFFFFF) / (float)0x01000000;
}
static float RandRange(float a, float b) { return LerpF(a, b, Rand01()); }

struct Particle {
    Vector2 pos, vel;
    Color   col;
    float   life;
    float   size;
};
static std::vector<Particle> g_particles;

static void EmitParticles(Vector2 p, Color c, int n, float, float speed) {
    for (int i = 0; i < n; ++i) {
        float ang = Rand01() * 2.0f * PI;
        float spd = RandRange(speed * 0.4f, speed);
        g_particles.push_back({{ p.x, p.y },
                               { cosf(ang) * spd, sinf(ang) * spd },
                               c, 1.0f, RandRange(1.5f, 3.5f)});
    }
}

static void UpdateParticles(float dt) {
    for (auto &pt : g_particles) {
        pt.pos.x += pt.vel.x * dt;
        pt.pos.y += pt.vel.y * dt;
        pt.life  -= dt * 0.8f;
        pt.vel.x *= 0.96f;
        pt.vel.y *= 0.96f;
    }
    g_particles.erase(
        std::remove_if(g_particles.begin(), g_particles.end(),
                       [](const Particle &p){ return p.life <= 0.0f; }),
        g_particles.end());
}

static void DrawParticles() {
    for (const auto &pt : g_particles) {
        Color c = pt.col;
        c.a = (unsigned char)(pt.life * 255);
        DrawCircleV(pt.pos, pt.size, c);
    }
}

struct Star {
    Vector2 pos;
    float   radius;
    float   twinklePhase;
    Color   col;
};
static std::vector<Star> g_stars;

static void InitStars() {
    g_stars.clear();
    for (int i = 0; i < 420; ++i) {
        Star s;
        s.pos = { Rand01() * LOGICAL_W, Rand01() * LOGICAL_H };
        s.radius = RandRange(0.8f, 2.4f);
        s.twinklePhase = Rand01() * 2.0f * PI;
        float huePick = Rand01();
        unsigned char r, g, b;
        if (huePick < 0.55f) {
            int k = 210 + (int)(Rand01() * 45);
            r = (unsigned char)k;
            g = (unsigned char)k;
            b = (unsigned char)(k + 10);
        } else if (huePick < 0.80f) {
            r = (unsigned char)(180 + Rand01() * 30);
            g = (unsigned char)(210 + Rand01() * 35);
            b = (unsigned char)255;
        } else if (huePick < 0.93f) {
            r = 255;
            g = (unsigned char)(210 + Rand01() * 30);
            b = (unsigned char)(140 + Rand01() * 40);
        } else {
            r = 255;
            g = (unsigned char)(140 + Rand01() * 40);
            b = (unsigned char)(120 + Rand01() * 30);
        }
        s.col = { r, g, b, 255 };
        g_stars.push_back(s);
    }
}

static void DrawStars(float t) {
    for (const auto &s : g_stars) {
        float tw = 0.6f + 0.4f * sinf(s.twinklePhase + t * 2.0f);
        DrawCircleV(s.pos, s.radius * tw, s.col);
    }
}

class GameObject {
protected:
    int    x, y;
    Color  tint;
    mutable float   angle;
    mutable Vector2 renderPos;

public:
    GameObject(int sx, int sy, Color c)
        : x(sx), y(sy), tint(c), angle(0.0f) {
        renderPos = GridToWorld(sx, sy);
    }
    virtual ~GameObject() = default;
    virtual void update() = 0;

    int     getX() const { return x; }
    int     getY() const { return y; }
    void    setPos(int nx, int ny) { x = nx; y = ny; }
    Color   getTint() const { return tint; }
    float   getAngle() const { return angle; }
    Vector2 getRenderPos() const { return renderPos; }

    void TickRender(float dt) const {
        Vector2 target = GridToWorld(x, y);
        renderPos.x = LerpF(renderPos.x, target.x, dt * 12.0f);
        renderPos.y = LerpF(renderPos.y, target.y, dt * 12.0f);
        angle += dt * 45.0f;
    }

    static Vector2 GridToWorld(int gx, int gy) {
        return { gx * CELL + CELL * 0.5f, gy * CELL + CELL * 0.5f };
    }
};

class Asteroid : public GameObject {
    int   resources;
    int   cooldown, timer;
    int   dx, dy;
    bool  isTowed;
    float pulse;

public:
    Asteroid(int sx, int sy, int res, int dirX, int dirY, int cd = 3)
        : GameObject(sx, sy, ORANGE),
          resources(res), cooldown(cd), timer(0),
          dx(dirX), dy(dirY), isTowed(false), pulse(0.0f) {}

    void update() override {
        if (isTowed) return;
        timer++;
        if (timer >= cooldown) { x += dx; y += dy; timer = 0; }
        pulse += 0.06f;
    }
    int harvest(int amount) {
        int taken = (resources >= amount) ? amount : resources;
        resources -= taken;
        return taken;
    }
    bool  isDepleted()   const { return resources <= 0; }
    void  setTowed(bool v)     { isTowed = v; }
    bool  getIsTowed()   const { return isTowed; }
    int   getResources() const { return resources; }
    float getPulse()     const { return pulse; }
};

class BaseStation : public GameObject {
    int stored;
    int radius;

public:
    BaseStation(int sx, int sy, int r = 3)
        : GameObject(sx, sy, GOLD), stored(0), radius(r) {}

    void update() override {}
    void addResources(int a) { stored += a; }
    int  getResources() const { return stored; }
    int  getRadius()    const { return radius; }

    bool isInside(int tx, int ty) const {
        return (tx >= x - radius && tx <= x + radius &&
                ty >= y - radius && ty <= y + radius);
    }
};

enum class DroneState { IDLE, MOVING, WORKING, RETURNING };

class Drone : public GameObject {
protected:
    int        vision;
    int        maxEnergy;
    int        energy;
    DroneState state;

public:
    Drone(int sx, int sy, Color c, int v, int me)
        : GameObject(sx, sy, c), vision(v), maxEnergy(me),
          energy(me), state(DroneState::IDLE) {}

    virtual void performAction() = 0;

    void recharge() {
        energy += 8;
        if (energy > maxEnergy) energy = maxEnergy;
    }
    void moveTo(int tx, int ty) {
        if (x < tx) x++; else if (x > tx) x--;
        if (y < ty) y++; else if (y > ty) y--;
    }
    int        getVision()    const { return vision; }
    int        getEnergy()    const { return energy; }
    int        getMaxEnergy() const { return maxEnergy; }
    DroneState getState()     const { return state; }
};

class ScoutDrone : public Drone {
public:
    ScoutDrone(int sx, int sy) : Drone(sx, sy, SKYBLUE, 5, 120) {}

    void performAction() override { energy -= 1; }
    void update()       override {}

    void updateKnowledge(std::vector<std::vector<int>>& map, int w, int h) {
        for (int dy = -vision; dy <= vision; ++dy)
            for (int dx = -vision; dx <= vision; ++dx) {
                int nx = x + dx, ny = y + dy;
                if (nx >= 0 && nx < w && ny >= 0 && ny < h)
                    if (dx * dx + dy * dy <= vision * vision)
                        map[ny][nx] = 60;
            }
    }

    void decideNextMove(const std::vector<std::vector<int>>& map,
                        int baseX, int baseY, int w, int h) {
        performAction();
        if (energy <= 30) { state = DroneState::RETURNING; moveTo(baseX, baseY); return; }
        if (energy == maxEnergy && state == DroneState::RETURNING) state = DroneState::WORKING;

        int bestScore = 999999, bestX = x, bestY = y;
        for (int ny = 0; ny < h; ny += 2)
            for (int nx = 0; nx < w; nx += 2) {
                int dist = std::abs(nx - x) + std::abs(ny - y);
                int score = map[ny][nx] * 2 + dist;
                if (score < bestScore) { bestScore = score; bestX = nx; bestY = ny; }
            }
        moveTo(bestX, bestY);
    }
};

class TransporterDrone : public Drone {
    Asteroid* target;

public:
    TransporterDrone(int sx, int sy)
        : Drone(sx, sy, LIME, 3, 100), target(nullptr) {}

    void performAction() override { energy -= 1; }
    void update()       override {}

    void decideNextMove(const std::vector<Asteroid*>& visible,
                        const BaseStation& base) {
        performAction();

        if (energy <= 25) {
            releaseAsteroid();
            state = DroneState::RETURNING;
            moveTo(base.getX(), base.getY());
            return;
        }

        if (target != nullptr) {
            if (base.isInside(x, y)) {
                releaseAsteroid();
                state = DroneState::IDLE;
            } else {
                state = DroneState::WORKING;
                moveTo(base.getX(), base.getY());
                if (target) target->setPos(x, y);
            }
            return;
        }

        Asteroid* best = nullptr;
        int minDist = 999999;
        for (auto* a : visible) {
            if (a->getIsTowed() || base.isInside(a->getX(), a->getY())) continue;
            int d = std::abs(a->getX() - x) + std::abs(a->getY() - y);
            if (d < minDist) { minDist = d; best = a; }
        }

        if (best != nullptr) {
            if (x == best->getX() && y == best->getY()) {
                target = best;
                target->setTowed(true);
            } else {
                state = DroneState::MOVING;
                moveTo(best->getX(), best->getY());
            }
        } else {
            state = DroneState::IDLE;
            if (!base.isInside(x, y)) moveTo(base.getX(), base.getY());
        }
    }

    void releaseAsteroid() {
        if (target) { target->setTowed(false); target = nullptr; }
    }
};

class MinerDrone : public Drone {
    int cargo, maxCargo, miningSpeed;

public:
    MinerDrone(int sx, int sy)
        : Drone(sx, sy, GOLD, 2, 80), cargo(0), maxCargo(20), miningSpeed(5) {}

    void performAction() override { energy -= 1; }
    void update()       override {}

    void decideNextMove(std::vector<Asteroid*>& baseAsters, BaseStation& base) {
        performAction();

        if (energy <= 15) {
            state = DroneState::RETURNING;
            moveTo(base.getX(), base.getY());
            return;
        }

        if (cargo >= maxCargo) {
            state = DroneState::RETURNING;
            if (x == base.getX() && y == base.getY()) {
                base.addResources(cargo);
                EmitParticles(GameObject::GridToWorld(x, y), GOLD, 14, 2.0f, 80.0f);
                cargo = 0;
                state = DroneState::IDLE;
            } else {
                moveTo(base.getX(), base.getY());
            }
            return;
        }

        Asteroid* tgt = nullptr;
        int minDist = 999999;
        for (auto* a : baseAsters) {
            if (a->isDepleted()) continue;
            int d = std::abs(a->getX() - x) + std::abs(a->getY() - y);
            if (d < minDist) { minDist = d; tgt = a; }
        }

        if (tgt != nullptr) {
            if (x == tgt->getX() && y == tgt->getY()) {
                state = DroneState::WORKING;
                int got = tgt->harvest(miningSpeed);
                cargo += got;
                if (got > 0)
                    EmitParticles(GameObject::GridToWorld(x, y), ORANGE, 4, 1.0f, 50.0f);
            } else {
                state = DroneState::MOVING;
                moveTo(tgt->getX(), tgt->getY());
            }
        } else {
            state = DroneState::IDLE;
            if (x != base.getX() || y != base.getY()) moveTo(base.getX(), base.getY());
        }
    }

    int getCargo() const { return cargo; }
};

class Simulation {
    BaseStation base{ GRID_W / 2, GRID_H / 2, 3 };
    std::vector<Asteroid*>          asteroids;
    std::vector<ScoutDrone*>        scouts;
    std::vector<TransporterDrone*>  transporters;
    std::vector<MinerDrone*>        miners;
    std::vector<std::vector<int>>   knowledge;

public:
    Simulation() {
        knowledge.assign(GRID_H, std::vector<int>(GRID_W, 0));
        scouts.push_back(new ScoutDrone(base.getX(), base.getY()));
        transporters.push_back(new TransporterDrone(base.getX(), base.getY()));
        miners.push_back(new MinerDrone(base.getX(), base.getY()));
        for (int i = 0; i < 4; ++i) spawnAsteroid();
    }

    ~Simulation() {
        for (auto* a : asteroids) delete a;
        for (auto* s : scouts) delete s;
        for (auto* t : transporters) delete t;
        for (auto* m : miners) delete m;
    }

    void spawnAsteroid() {
        int sx = (Rand01() < 0.5f) ? 0 : GRID_W - 1;
        int sy = (int)(Rand01() * GRID_H);
        int dx = (sx == 0) ? 1 : -1;
        int dy = (int)(RandRange(-1.0f, 1.0f));
        if (dy == 0) dy = (Rand01() < 0.5f) ? -1 : 1;
        int res = (int)RandRange(40.0f, 80.0f);
        asteroids.push_back(new Asteroid(sx, sy, res, dx, dy));
    }

    void update() {
        for (int y = 0; y < GRID_H; ++y)
            for (int x = 0; x < GRID_W; ++x)
                if (knowledge[y][x] > 0) knowledge[y][x]--;

        for (auto* s : scouts) {
            s->updateKnowledge(knowledge, GRID_W, GRID_H);
            s->decideNextMove(knowledge, base.getX(), base.getY(), GRID_W, GRID_H);
            if (base.isInside(s->getX(), s->getY())) s->recharge();
        }

        for (auto it = asteroids.begin(); it != asteroids.end();) {
            if (!base.isInside((*it)->getX(), (*it)->getY())) (*it)->update();
            if ((*it)->isDepleted() ||
                (*it)->getX() < 0 || (*it)->getX() >= GRID_W ||
                (*it)->getY() < 0 || (*it)->getY() >= GRID_H) {
                delete *it;
                it = asteroids.erase(it);
            } else {
                ++it;
            }
        }

        std::vector<Asteroid*> visible;
        for (auto* a : asteroids)
            if (knowledge[a->getY()][a->getX()] > 0) visible.push_back(a);
        for (auto* t : transporters) {
            t->decideNextMove(visible, base);
            if (base.isInside(t->getX(), t->getY())) t->recharge();
        }

        std::vector<Asteroid*> insideBase;
        for (auto* a : asteroids)
            if (base.isInside(a->getX(), a->getY())) insideBase.push_back(a);
        for (auto* m : miners) {
            m->decideNextMove(insideBase, base);
            if (base.isInside(m->getX(), m->getY())) m->recharge();
        }

        if (asteroids.size() < 7 && (int)(Rand01() * 8) == 0)
            spawnAsteroid();
    }

    const BaseStation& getBase() const { return base; }
    const std::vector<Asteroid*>& getAsteroids()      const { return asteroids; }
    const std::vector<ScoutDrone*>& getScouts()       const { return scouts; }
    const std::vector<TransporterDrone*>& getTransports() const { return transporters; }
    const std::vector<MinerDrone*>& getMiners()       const { return miners; }
    const std::vector<std::vector<int>>& getKnowledge() const { return knowledge; }
};

static void DrawWorldGrid() {
    Color lineCol = Fade({ 120, 160, 220, 255 }, 0.20f);
    for (int x = 0; x <= GRID_W; ++x)
        DrawLineEx({ (float)(x * CELL), 0 }, { (float)(x * CELL), GRID_H * CELL },
                   1.0f, lineCol);
    for (int y = 0; y <= GRID_H; ++y)
        DrawLineEx({ 0, (float)(y * CELL) }, { GRID_W * CELL, (float)(y * CELL) },
                   1.0f, lineCol);
}

static void DrawFogOfWar(const std::vector<std::vector<int>>& know) {
    for (int y = 0; y < GRID_H; ++y)
        for (int x = 0; x < GRID_W; ++x) {
            if (know[y][x] <= 0) {
                DrawRectangle(x * CELL, y * CELL, (int)CELL, (int)CELL,
                              Fade({ 4, 6, 16, 255 }, 0.55f));
            } else if (know[y][x] < 30) {
                DrawRectangle(x * CELL, y * CELL, (int)CELL, (int)CELL,
                              Fade({ 4, 6, 16, 255 }, 0.20f));
            }
        }
}

static void DrawBase(const BaseStation& base, float t) {
    Vector2 c = base.getRenderPos();
    int r = base.getRadius();

    float pulse = 0.5f + 0.5f * sinf(t * 2.5f);
    float outerR = r * CELL + pulse * 28.0f;

    DrawCircleV(c, outerR,         Fade(GOLD, 0.16f));
    DrawCircleV(c, outerR * 0.75f, Fade(GOLD, 0.22f));
    DrawCircleV(c, outerR * 0.50f, Fade(GOLD, 0.30f));
    DrawCircleV(c, r * CELL, Fade(SKYBLUE, 0.18f));

    float rad = CELL * 0.85f;
    DrawCircleV(c, rad * 1.25f, Fade(GOLD, 0.55f));
    DrawCircleV(c, rad, GOLD);
    DrawCircleV(c, rad * 0.75f, ORANGE);
    DrawCircleV(c, rad * 0.45f, YELLOW);
    DrawCircleV(c, rad * 0.20f, WHITE);
    DrawCircleLines((int)c.x, (int)c.y, rad, WHITE);

    for (int i = 0; i < 4; ++i) {
        float a = t * (1.4f + i * 0.35f) + i * (PI / 2.0f);
        Vector2 beam = { c.x + cosf(a) * CELL * 1.6f,
                         c.y + sinf(a) * CELL * 1.6f };
        DrawLineEx(c, beam, 2.5f, Fade(WHITE, 0.75f));
    }
}

static void DrawAsteroid(const Asteroid* a) {
    Vector2 c = a->getRenderPos();
    float pulse = 0.5f + 0.5f * sinf(a->getPulse());
    float rad = CELL * 0.65f + pulse * 2.5f;

    DrawCircleV(c, rad * 1.35f, Fade(ORANGE, 0.28f));
    DrawCircleV(c, rad * 1.10f, Fade(ORANGE, 0.45f));

    const int N = 9;
    Vector2 pts[9];
    for (int i = 0; i < N; ++i) {
        float ang = i * (2 * PI / N) + a->getAngle() * 0.02f;
        float rr = rad * (0.85f + 0.15f * sinf(i * 1.3f));
        pts[i] = { c.x + cosf(ang) * rr, c.y + sinf(ang) * rr };
    }
    for (int i = 1; i < N - 1; ++i)
        DrawTriangle(pts[0], pts[i], pts[i + 1], Fade(ORANGE, 0.85f));
    for (int i = 0; i < N; ++i)
        DrawLineEx(pts[i], pts[(i + 1) % N], 2.5f, MAROON);
    DrawCircleV(c, rad * 0.55f, Fade(YELLOW, 0.55f));
    DrawCircleV(c, rad * 0.30f, Fade(WHITE, 0.45f));

    float hpw = CELL * 1.0f;
    float hx  = c.x - hpw * 0.5f;
    float hy  = c.y - CELL * 0.85f;
    float frac = (float)a->getResources() / 80.0f;
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;
    DrawRectangle((int)hx - 1, (int)hy - 1, (int)hpw + 2, 6, Fade(BLACK, 0.75f));
    DrawRectangle((int)hx,     (int)hy,     (int)hpw,     4, Fade(DARKGRAY, 0.85f));
    DrawRectangle((int)hx,     (int)hy,     (int)(hpw * frac), 4, ORANGE);
}

static void DrawDroneShape(const Drone* d, float t) {
    Vector2 c = d->getRenderPos();
    Color c1 = d->getTint();
    Color c2 = WHITE;

    DrawCircleV(c, CELL * 0.95f, Fade(c1, 0.35f));
    DrawCircleV(c, CELL * 0.70f, Fade(c1, 0.65f));

    Vector2 body[4] = {
        { c.x,                        c.y - CELL * 0.55f },
        { c.x + CELL * 0.55f,        c.y                  },
        { c.x,                        c.y + CELL * 0.55f },
        { c.x - CELL * 0.55f,        c.y                  }
    };
    DrawTriangle(body[0], body[1], body[2], c1);
    DrawTriangle(body[0], body[2], body[3], c1);
    for (int i = 0; i < 4; ++i)
        DrawLineEx(body[i], body[(i + 1) % 4], 2.5f, c2);

    for (int i = 0; i < 4; ++i) {
        float ang = t * 6.0f + i * (PI / 2.0f);
        Vector2 tip = { c.x + cosf(ang) * CELL * 0.75f,
                        c.y + sinf(ang) * CELL * 0.75f };
        DrawCircleV(tip, 4.0f, c2);
        DrawCircleV(tip, 2.0f, Fade(c1, 0.9f));
        DrawLineEx(c, tip, 2.0f, Fade(c2, 0.7f));
    }

    float blink = 0.5f + 0.5f * sinf(t * 6.0f);
    DrawCircleV(c, 4.0f + 2.0f * blink, Fade(WHITE, 0.95f));
}

static void DrawDroneLabel(const Drone* d, const char* name) {
    Vector2 c = d->getRenderPos();
    int tw = MeasureTextRu(name, 11);
    DrawTextRu(name, (int)c.x - tw / 2, (int)c.y - (int)(CELL * 1.05f), 11, WHITE);
}

static void DrawEnergyBar(const Drone* d) {
    Vector2 c = d->getRenderPos();
    float w = CELL * 1.0f;
    float x = c.x - w * 0.5f;
    float y = c.y + CELL * 0.75f;
    float frac = (float)d->getEnergy() / (float)d->getMaxEnergy();
    if (frac < 0.0f) frac = 0.0f;
    Color eColor = (frac > 0.5f) ? GREEN : (frac > 0.25f ? YELLOW : RED);
    DrawRectangle((int)x - 1, (int)y - 1, (int)w + 2, 7, Fade(BLACK, 0.85f));
    DrawRectangle((int)x,     (int)y,     (int)w,     5, Fade(DARKGRAY, 0.95f));
    DrawRectangle((int)x,     (int)y,     (int)(w * frac), 5, eColor);
}

static void DrawVisionRange(const ScoutDrone* s) {
    if (s->getEnergy() <= 30) return;
    Vector2 c = s->getRenderPos();
    int r = s->getVision();
    DrawCircleV(c, (float)r * CELL, Fade(SKYBLUE, 0.10f));
    DrawCircleLines((int)c.x, (int)c.y, (float)r * CELL, Fade(SKYBLUE, 0.75f));
    DrawCircleLines((int)c.x, (int)c.y, (float)r * CELL * 0.5f, Fade(SKYBLUE, 0.35f));
}

static const char* DroneStateName(DroneState s) {
    switch (s) {
        case DroneState::IDLE:      return "ПРОСТОЙ";
        case DroneState::MOVING:    return "ДВИЖЕНИЕ";
        case DroneState::WORKING:   return "РАБОТА";
        case DroneState::RETURNING: return "ВОЗВРАТ";
    }
    return "НЕИЗВЕСТНО";
}

static void DrawWorldText(const Simulation& sim) {
    const auto& base = sim.getBase();
    Vector2 c = base.getRenderPos();
    float rad = CELL * 0.85f;
    const char* lbl = TextFormat("РУДА %d", base.getResources());
    int tw = MeasureTextRu(lbl, 14);
    DrawTextRu(lbl, (int)c.x - tw / 2, (int)c.y + (int)(rad * 1.4f), 14, GOLD);

    const auto& know = sim.getKnowledge();
    for (auto* a : sim.getAsteroids()) {
        bool visible = know[a->getY()][a->getX()] > 0 ||
                       base.isInside(a->getX(), a->getY());
        if (visible && a->getResources() > 0) {
            Vector2 ac = a->getRenderPos();
            float hy = ac.y - CELL * 0.85f;
            const char* albl = TextFormat("%d", a->getResources());
            int atw = MeasureTextRu(albl, 11);
            DrawTextRu(albl, (int)ac.x - atw / 2, (int)hy - 14, 11, ORANGE);
        }
    }

    for (auto* s : sim.getScouts())     DrawDroneLabel(s, "РАЗВЕДЧИК");
    for (auto* t : sim.getTransports()) DrawDroneLabel(t, "ПЕРЕВОЗЧИК");
    for (auto* m : sim.getMiners())     DrawDroneLabel(m, "ШАХТЁР");
}

static void DrawHUD(const Simulation& sim, int fps, float speed,
                    bool paused, bool showFog) {
    int x0 = (int)(GRID_W * CELL);

    DrawRectangle(x0, 0, (int)HUD_W, LOGICAL_H, Fade({ 10, 14, 28, 255 }, 0.78f));
    DrawRectangle(x0, 0, (int)HUD_W, 4, GOLD);
    DrawRectangle(x0, LOGICAL_H - 4, (int)HUD_W, 4, GOLD);
    DrawLine(x0 + 1, 0, x0 + 1, LOGICAL_H, Fade({ 120, 160, 220, 255 }, 0.25f));

    int tx = x0 + 22;
    int ty = 28;
    DrawTextRu("ДРОННАЯ СТАНЦИЯ", tx, ty, 26, GOLD); ty += 32;
    DrawLine(tx, ty, x0 + (int)HUD_W - 22, ty, Fade(GOLD, 0.45f)); ty += 16;

    DrawTextRu(TextFormat("Руды: %d", sim.getBase().getResources()),
               tx, ty, 20, ORANGE); ty += 26;
    DrawTextRu(TextFormat("Астероидов: %d", (int)sim.getAsteroids().size()),
               tx, ty, 16, WHITE); ty += 22;
    ty += 6;
    DrawLine(tx, ty, x0 + (int)HUD_W - 22, ty, Fade({ 120, 160, 220, 255 }, 0.25f));
    ty += 14;
    DrawTextRu("Дроны", tx, ty, 18, SKYBLUE); ty += 24;

    auto row = [&](const char* name, Color col, int e, int me, DroneState st) {
        DrawCircle(tx + 9, ty + 9, 8, col);
        DrawCircleLines(tx + 9, ty + 9, 8, WHITE);
        DrawTextRu(name, tx + 26, ty, 15, WHITE);

        float bw = HUD_W - 70.0f;
        float frac = (float)e / (float)(me > 0 ? me : 1);
        Color eColor = (frac > 0.5f) ? GREEN : (frac > 0.25f ? YELLOW : RED);
        DrawRectangle((int)(tx + 26), (int)(ty + 18), (int)bw, 5, Fade(BLACK, 0.85f));
        DrawRectangle((int)(tx + 26), (int)(ty + 18), (int)(bw * frac), 5, eColor);
        DrawTextRu(TextFormat("%d/%d", e, me), tx + 26, ty + 26, 11, LIGHTGRAY);

        const char* sname = DroneStateName(st);
        Color sc = (st == DroneState::WORKING)   ? LIME :
                   (st == DroneState::RETURNING) ? GOLD :
                   (st == DroneState::MOVING)    ? SKYBLUE :
                                                   Fade(WHITE, 0.6f);
        DrawTextRu(sname, tx + 26 + (int)bw - 50, ty + 26, 11, sc);

        ty += 50;
    };

    for (auto* s : sim.getScouts())
        row("Разведчик", s->getTint(), s->getEnergy(), s->getMaxEnergy(), s->getState());
    for (auto* t : sim.getTransports())
        row("Перевозчик", t->getTint(), t->getEnergy(), t->getMaxEnergy(), t->getState());
    for (auto* m : sim.getMiners())
        row("Шахтёр",   m->getTint(), m->getEnergy(), m->getMaxEnergy(), m->getState());

    int fy = LOGICAL_H - 180;
    DrawLine(tx, fy, x0 + (int)HUD_W - 22, fy, Fade(GOLD, 0.45f)); fy += 14;
    DrawTextRu("Управление", tx, fy, 15, SKYBLUE); fy += 20;
    DrawTextRu("ПРОБЕЛ  пауза",         tx, fy, 13, LIGHTGRAY); fy += 16;
    DrawTextRu("+ / -    скорость",     tx, fy, 13, LIGHTGRAY); fy += 16;
    DrawTextRu("F        туман войны",   tx, fy, 13, LIGHTGRAY); fy += 16;
    DrawTextRu("Q / ESC  выход",         tx, fy, 13, LIGHTGRAY); fy += 22;

    DrawTextRu(TextFormat("Скорость: %.2fx", speed), tx, fy, 14, GOLD); fy += 16;
    DrawTextRu(TextFormat("FPS: %d  %s", fps, paused ? "[ПАУЗА]" : ""),
               tx, fy, 14, paused ? RED : Fade(WHITE, 0.9f));
    fy += 16;
    DrawTextRu(TextFormat("Туман: %s", showFog ? "ВКЛ" : "ВЫКЛ"),
               tx, fy, 13, showFog ? SKYBLUE : Fade(WHITE, 0.55f));
}

int main() {
    std::srand((unsigned)std::time(nullptr));
    g_seed = (unsigned)std::time(nullptr) ^ 0xA5A5A5A5u;

    LOGICAL_W = (int)(GRID_W * CELL + HUD_W);
    LOGICAL_H = (int)(GRID_H * CELL);

    int monW = 1600, monH = 900;
    if (GetMonitorCount() > 0) {
        int mon = GetCurrentMonitor();
        monW = GetMonitorWidth(mon);
        monH = GetMonitorHeight(mon);
    }
    const int marginW = 40;
    const int marginH = 80;
    int maxW = monW - marginW;
    int maxH = monH - marginH;
    if (maxW < MIN_WIN_W) maxW = MIN_WIN_W;
    if (maxH < MIN_WIN_H) maxH = MIN_WIN_H;

    const char* envW = std::getenv("SIM_WIN_W");
    const char* envH = std::getenv("SIM_WIN_H");
    int reqW = (envW && *envW) ? std::atoi(envW) : INIT_WIN_W;
    int reqH = (envH && *envH) ? std::atoi(envH) : INIT_WIN_H;
    if (reqW <= 0) reqW = maxW;
    if (reqH <= 0) reqH = maxH;

    WIN_W = std::min(reqW, maxW);
    WIN_H = std::min(reqH, maxH);
    if (WIN_W < MIN_WIN_W) WIN_W = MIN_WIN_W;
    if (WIN_H < MIN_WIN_H) WIN_H = MIN_WIN_H;

    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE);
    InitWindow(WIN_W, WIN_H, "Симуляция дронной добычи руды — Raylib");
    SetWindowSize(WIN_W, WIN_H);
    SetWindowMinSize(MIN_WIN_W, MIN_WIN_H);

    {
        int mon = (GetMonitorCount() > 0) ? GetCurrentMonitor() : 0;
        int sx = (GetMonitorWidth(mon)  - WIN_W) / 2;
        int sy = (GetMonitorHeight(mon) - WIN_H) / 2;
        if (sx < 0) sx = 0;
        if (sy < 0) sy = 0;
        SetWindowPosition(sx, sy);
    }

    int codepoints[512] = { 0 };
    for (int i = 0; i < 95; i++) codepoints[i] = 32 + i;
    for (int i = 0; i < 255; i++) codepoints[95 + i] = 0x400 + i;

    g_font = LoadFontEx("font.ttf", 36, codepoints, 350);
    SetTextureFilter(g_font.texture, TEXTURE_FILTER_BILINEAR);

    SetTargetFPS(60);
    InitAudioDevice();

    RenderTexture2D scene = LoadRenderTexture(LOGICAL_W, LOGICAL_H);
    SetTextureFilter(scene.texture, TEXTURE_FILTER_BILINEAR);

    InitStars();
    Simulation sim;

    bool  paused   = false;
    bool  showFog  = true;
    float simSpeed = 1.0f;
    double acc     = 0.0;
    const double stepDt = 0.15;
    float timeAcc   = 0.0f;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        timeAcc += dt;

        WIN_W = GetScreenWidth();
        WIN_H = GetScreenHeight();

        if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_Q)) break;
        if (IsKeyPressed(KEY_SPACE))  paused = !paused;
        if (IsKeyPressed(KEY_F))      showFog = !showFog;
        if (IsKeyPressed(KEY_EQUAL) || IsKeyPressed(KEY_KP_ADD))
            simSpeed += 0.25f;
        if (IsKeyPressed(KEY_MINUS) || IsKeyPressed(KEY_KP_SUBTRACT))
            simSpeed = std::max(0.25f, simSpeed - 0.25f);

        if (!paused) {
            acc += dt * simSpeed;
            while (acc >= stepDt) { sim.update(); acc -= stepDt; }
        }

        for (auto* s : sim.getScouts())      s->TickRender(dt);
        for (auto* t : sim.getTransports())  t->TickRender(dt);
        for (auto* m : sim.getMiners())      m->TickRender(dt);
        for (auto* a : sim.getAsteroids())   a->TickRender(dt);
        sim.getBase().TickRender(dt);

        UpdateParticles(dt);

        BeginTextureMode(scene);
        ClearBackground({ 18, 22, 46, 255 });

        Vector2 nebC = { GRID_W * CELL * 0.5f, GRID_H * CELL * 0.5f };
        DrawCircleV(nebC, GRID_W * CELL * 1.4f, Fade({ 80,  40, 140, 255 }, 0.18f));
        DrawCircleV(nebC, GRID_W * CELL * 1.0f, Fade({ 50,  80, 180, 255 }, 0.22f));
        DrawCircleV(nebC, GRID_W * CELL * 0.7f, Fade({ 30, 160, 220, 255 }, 0.20f));
        DrawCircleV(nebC, GRID_W * CELL * 0.4f, Fade({ 240, 180, 120, 255 }, 0.10f));
        DrawCircleV({ nebC.x * 0.6f, nebC.y * 1.3f }, GRID_W * CELL * 0.55f,
                     Fade({ 200, 80, 200, 255 }, 0.14f));
        DrawCircleV({ nebC.x * 1.4f, nebC.y * 0.6f }, GRID_W * CELL * 0.45f,
                     Fade({ 60, 220, 200, 255 }, 0.12f));

        DrawStars(timeAcc);

        DrawWorldGrid();
        if (showFog) DrawFogOfWar(sim.getKnowledge());

        DrawBase(sim.getBase(), timeAcc);

        const auto& know = sim.getKnowledge();
        for (auto* a : sim.getAsteroids()) {
            bool visible = know[a->getY()][a->getX()] > 0 ||
                           sim.getBase().isInside(a->getX(), a->getY());
            if (visible) DrawAsteroid(a);
        }

        for (auto* s : sim.getScouts()) DrawVisionRange(s);

        for (auto* s : sim.getScouts())     { DrawDroneShape(s, timeAcc); DrawEnergyBar(s); }
        for (auto* t : sim.getTransports()) { DrawDroneShape(t, timeAcc); DrawEnergyBar(t); }
        for (auto* m : sim.getMiners())     { DrawDroneShape(m, timeAcc); DrawEnergyBar(m); }

        DrawParticles();
        EndTextureMode();

        BeginDrawing();
        ClearBackground({ 4, 6, 14, 255 });

        float scale = std::min((float)WIN_W / (float)LOGICAL_W,
                               (float)WIN_H / (float)LOGICAL_H);
        float dstW  = LOGICAL_W * scale;
        float dstH  = LOGICAL_H * scale;
        float dstX  = (WIN_W - dstW) * 0.5f;
        float dstY  = (WIN_H - dstH) * 0.5f;

        Rectangle src = { 0, 0, (float)scene.texture.width,
                                 -(float)scene.texture.height };
        Rectangle dst = { dstX, dstY, dstW, dstH };
        Vector2   org = { 0.0f, 0.0f };
        DrawTexturePro(scene.texture, src, dst, org, 0.0f, WHITE);

        Camera2D hudCam = { { dstX, dstY }, { 0.0f, 0.0f }, 0.0f, scale };

        BeginMode2D(hudCam);
        DrawWorldText(sim);
        DrawHUD(sim, GetFPS(), simSpeed, paused, showFog);
        EndMode2D();

        EndDrawing();
    }

    UnloadFont(g_font);
    UnloadRenderTexture(scene);
    CloseAudioDevice();
    CloseWindow();
    return 0;
}
