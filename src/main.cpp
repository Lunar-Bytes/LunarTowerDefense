#include <switch.h>
#include <SDL2/SDL.h>
#include <vector>
#include <cmath>
#include <algorithm>

// --- Constants & Config ---
const int SCREEN_W = 1280;
const int SCREEN_H = 720;
const int CELL = 40;
const int COLS = SCREEN_W / CELL;
const int ROWS = SCREEN_H / CELL;

enum State { PLAY, MENU_UPGRADE };
State gameState = PLAY;

// --- Structs ---
struct Bullet {
    float x, y, dx, dy;
    int damage;
    bool active;
};

struct Zombie {
    float x, y;
    int targetWP;
    float hp, maxHp;
    bool active;
};

struct Tower {
    int col, row, type;
    int damage, range, fireRate, timer;
};

struct TowerDef {
    int type;
    int r, g, b, cost;
    int dmg, rng, rate;
};

// --- Globals ---
int mapGrid[ROWS][COLS] = {0};
std::vector<std::pair<int, int>> waypoints = {{0,2}, {5,2}, {5,8}, {15,8}, {15,3}, {25,3}, {25,14}, {31,14}};
std::vector<Tower> towers;
std::vector<Zombie> zombies;
std::vector<Bullet> bullets;

int money = 600;
int lives = 10;
int waveNum = 0;

TowerDef shop[4] = {
    {1, 50, 150, 255, 100, 25, 200, 30},  // Blue: Basic
    {2, 255, 80, 50, 250, 100, 400, 80},  // Red: Sniper
    {3, 180, 50, 255, 350, 15, 150, 12},  // Purple: Rapid
    {4, 255, 220, 0, 500, 40, 250, 20}    // Gold: Heavy
};

// --- Helper: Bullet Spawner ---
void spawnBullet(float x, float y, float tx, float ty, int dmg) {
    float angle = atan2(ty - y, tx - x);
    bullets.push_back({x, y, (float)cos(angle) * 10.0f, (float)sin(angle) * 10.0f, dmg, true});
}

int main(int argc, char **argv) {
    // Switch Hardware Init
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);

    SDL_Init(SDL_INIT_VIDEO);
    SDL_Window* window = SDL_CreateWindow("Lunar TD v1.6", 0, 0, SCREEN_W, SCREEN_H, 0);
    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);

    // Build the Path on the grid
    for (size_t i = 0; i < waypoints.size() - 1; i++) {
        int x1 = waypoints[i].first, y1 = waypoints[i].second;
        int x2 = waypoints[i+1].first, y2 = waypoints[i+1].second;
        if (x1 == x2) {
            for (int y = std::min(y1, y2); y <= std::max(y1, y2); y++) mapGrid[y][x1] = 1;
        } else {
            for (int x = std::min(x1, x2); x <= std::max(x1, x2); x++) mapGrid[y1][x] = 1;
        }
    }

    int selIdx = 0, gridX = 16, gridY = 9;
    int holdTX = 0, holdTY = 0;
    bool inWave = false;
    int waveTimer = 0;

    // Timing
    const int FPS = 60;
    const int FRAME_DELAY = 1000 / FPS;

    while (appletMainLoop()) {
        uint32_t frameStart = SDL_GetTicks();
        padUpdate(&pad);
        u64 kDown = padGetButtonsDown(&pad);
        u64 kHeld = padGetButtons(&pad); 

        // Toggle Upgrade Menu
        if (kDown & HidNpadButton_B) gameState = (gameState == PLAY) ? MENU_UPGRADE : PLAY;

        if (gameState == PLAY) {
            // Tower Cycling
            if (kDown & HidNpadButton_Plus) selIdx = (selIdx + 1) % 4;
            if (kDown & HidNpadButton_Minus) selIdx = (selIdx - 1 < 0) ? 3 : selIdx - 1;

            // Hold-to-Scroll Grid Movement
            auto processAxis = [&](u64 neg, u64 pos, int &coord, int &timer, int maxVal) {
                if (kHeld & neg) {
                    timer++;
                    if (timer == 1 || (timer > 12 && timer % 4 == 0)) coord--;
                } else if (kHeld & pos) {
                    timer++;
                    if (timer == 1 || (timer > 12 && timer % 4 == 0)) coord++;
                } else { timer = 0; }
                coord = std::clamp(coord, 0, maxVal - 1);
            };

            processAxis(HidNpadButton_AnyLeft | HidNpadButton_StickLLeft, 
                        HidNpadButton_AnyRight | HidNpadButton_StickLRight, gridX, holdTX, COLS);
            processAxis(HidNpadButton_AnyUp | HidNpadButton_StickLUp, 
                        HidNpadButton_AnyDown | HidNpadButton_StickLDown, gridY, holdTY, ROWS);

            // Placement
            if (kDown & HidNpadButton_A) {
                if (mapGrid[gridY][gridX] == 0 && money >= shop[selIdx].cost) {
                    towers.push_back({gridX, gridY, shop[selIdx].type, shop[selIdx].dmg, shop[selIdx].rng, shop[selIdx].rate, 0});
                    mapGrid[gridY][gridX] = 2; 
                    money -= shop[selIdx].cost;
                }
            }

            // Wave Start (X) - FIXED: No more crash
            if ((kDown & HidNpadButton_X) && !inWave) {
                inWave = true;
                waveNum++;
                waveTimer = 0;
                zombies.clear(); 
                bullets.clear();
            }
        }

        // --- Game Logic ---
        if (inWave) {
            waveTimer++;
            // Spawning
            if (waveTimer % 45 == 0 && waveTimer < (200 + waveNum * 60)) {
                float startHP = 100.0f + (waveNum * 35.0f);
                zombies.push_back({(float)waypoints[0].first * CELL, (float)waypoints[0].second * CELL, 1, startHP, startHP, true});
            }

            // Move Zombies
            for (auto &z : zombies) {
                if (!z.active) continue;
                float tx = waypoints[z.targetWP].first * CELL;
                float ty = waypoints[z.targetWP].second * CELL;
                float dx = tx - z.x, dy = ty - z.y;
                float dist = sqrt(dx*dx + dy*dy);

                if (dist < 5.0f) {
                    z.targetWP++;
                    if ((size_t)z.targetWP >= waypoints.size()) {
                        z.active = false;
                        lives = std::max(0, lives - 1);
                    }
                } else {
                    z.x += (dx / dist) * 2.2f;
                    z.y += (dy / dist) * 2.2f;
                }
            }

            // Bullet Logic
            for (auto &b : bullets) {
                if (!b.active) continue;
                b.x += b.dx; b.y += b.dy;
                if (b.x < 0 || b.x > SCREEN_W || b.y < 0 || b.y > SCREEN_H) b.active = false;
                
                for (auto &z : zombies) {
                    if (z.active && hypot(z.x + 20 - b.x, z.y + 20 - b.y) < 20) {
                        z.hp -= b.damage;
                        b.active = false;
                        if (z.hp <= 0) { z.active = false; money += 25; }
                        break;
                    }
                }
            }

            // Tower Logic
            for (auto &t : towers) {
                t.timer++;
                if (t.timer >= t.fireRate) {
                    for (auto &z : zombies) {
                        if (z.active && hypot((t.col * CELL + 20) - (z.x + 20), (t.row * CELL + 20) - (z.y + 20)) < t.range) {
                            spawnBullet(t.col * CELL + 20, t.row * CELL + 20, z.x + 10, z.y + 10, t.damage);
                            t.timer = 0;
                            break;
                        }
                    }
                }
            }

            // CLEANUP (SAFE ERASE)
            zombies.erase(std::remove_if(zombies.begin(), zombies.end(), [](const Zombie& z){ return !z.active; }), zombies.end());
            bullets.erase(std::remove_if(bullets.begin(), bullets.end(), [](const Bullet& b){ return !b.active; }), bullets.end());
            
            if (zombies.empty() && waveTimer > 300) inWave = false;
        }

        // --- Rendering ---
        SDL_SetRenderDrawColor(renderer, 15, 15, 30, 255);
        SDL_RenderClear(renderer);

        // Draw Map
        for(int r=0; r<ROWS; r++) {
            for(int c=0; c<COLS; c++) {
                SDL_Rect rect = {c*CELL, r*CELL, CELL, CELL};
                if(mapGrid[r][c] == 1) SDL_SetRenderDrawColor(renderer, 60, 60, 70, 255);
                else if(mapGrid[r][c] == 2) SDL_SetRenderDrawColor(renderer, 40, 40, 100, 255);
                else SDL_SetRenderDrawColor(renderer, 25, 45, 25, 255);
                SDL_RenderFillRect(renderer, &rect);
            }
        }

        // Draw Entities
        for(auto& b : bullets) {
            SDL_Rect br = {(int)b.x, (int)b.y, 6, 6};
            SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
            SDL_RenderFillRect(renderer, &br);
        }
        for(auto& z : zombies) {
            SDL_Rect zr = {(int)z.x + 8, (int)z.y + 8, 24, 24};
            SDL_SetRenderDrawColor(renderer, 100, 255, 100, 255);
            SDL_RenderFillRect(renderer, &zr);
        }
        for(auto& t : towers) {
            SDL_Rect tr = {t.col*CELL + 4, t.row*CELL + 4, 32, 32};
            TowerDef d = shop[t.type-1];
            SDL_SetRenderDrawColor(renderer, d.r, d.g, d.b, 255);
            SDL_RenderFillRect(renderer, &tr);
        }

        // UI: Centered Health Bar
        SDL_Rect hbOut = {538, 18, 204, 34};
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255); SDL_RenderDrawRect(renderer, &hbOut);
        SDL_Rect hbIn = {540, 20, lives * 20, 30};
        SDL_SetRenderDrawColor(renderer, 220, 0, 40, 255); SDL_RenderFillRect(renderer, &hbIn);

        // UI: Bottom Shop
        SDL_Rect sBar = {390, 640, 500, 70};
        SDL_SetRenderDrawColor(renderer, 30, 30, 40, 180); SDL_RenderFillRect(renderer, &sBar);
        for(int i=0; i<4; i++) {
            SDL_Rect s = {410 + (i*120), 650, 50, 50};
            SDL_SetRenderDrawColor(renderer, shop[i].r, shop[i].g, shop[i].b, 255);
            SDL_RenderFillRect(renderer, &s);
            if(i == selIdx) {
                SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
                SDL_RenderDrawRect(renderer, &s);
                SDL_Rect ins = {s.x+2, s.y+2, s.w-4, s.h-4}; SDL_RenderDrawRect(renderer, &ins);
            }
        }

        // Grid Cursor
        SDL_Rect cur = {gridX*CELL, gridY*CELL, CELL, CELL};
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 150);
        SDL_RenderDrawRect(renderer, &cur);

        SDL_RenderPresent(renderer);

        // FPS Limiter
        int frameTime = SDL_GetTicks() - frameStart;
        if (FRAME_DELAY > frameTime) SDL_Delay(FRAME_DELAY - frameTime);
    }

    SDL_Quit();
    return 0;
}