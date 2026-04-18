#include <switch.h>
#include <SDL2/SDL.h>
#include <vector>
#include <cmath>
#include <algorithm>
#include <string>

const int SCREEN_W = 1280, SCREEN_H = 720, CELL = 40;
const int COLS = SCREEN_W / CELL, ROWS = SCREEN_H / CELL;

enum State { PLAY, MENU_UPGRADE, GAMEOVER };
State gameState = PLAY;

struct Bullet { float x, y, dx, dy; int damage; bool active; };
struct Zombie { float x, y; int targetWP; float hp, maxHp; bool active; };
struct Tower { 
    int col, row, type; 
    int damage, range, fireRate, timer; 
    int totalInvested; // Track total spent for selling
    int upgradeCost;
};

struct TowerDef { int type; int r, g, b, cost; int dmg, rng, rate; };
TowerDef shop[4] = {
    {1, 50, 150, 255, 100, 25, 200, 30},
    {2, 255, 80, 50, 250, 100, 400, 80},
    {3, 180, 50, 255, 350, 15, 150, 12},
    {4, 255, 220, 0, 500, 40, 250, 20}
};

// Globals
int mapGrid[ROWS][COLS] = {0};
std::vector<std::pair<int, int>> waypoints = {{0,2}, {5,2}, {5,8}, {15,8}, {15,3}, {25,3}, {25,14}, {31,14}};
std::vector<Tower> towers;
std::vector<Zombie> zombies;
std::vector<Bullet> bullets;
int money = 600, lives = 10, waveNum = 0;

int main(int argc, char **argv) {
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad; padInitializeDefault(&pad);
    SDL_Init(SDL_INIT_VIDEO);
    SDL_Window* window = SDL_CreateWindow("Lunar TD v1.8", 0, 0, SCREEN_W, SCREEN_H, 0);
    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);

    // Initial Path Build
    for (size_t i = 0; i < waypoints.size() - 1; i++) {
        int x1 = waypoints[i].first, y1 = waypoints[i].second;
        int x2 = waypoints[i+1].first, y2 = waypoints[i+1].second;
        if (x1 == x2) for (int y = std::min(y1, y2); y <= std::max(y1, y2); y++) mapGrid[y][x1] = 1;
        else for (int x = std::min(x1, x2); x <= std::max(x1, x2); x++) mapGrid[y1][x] = 1;
    }

    int selIdx = 0, gridX = 16, gridY = 9, hTX = 0, hTY = 0;
    bool inWave = false; int waveTimer = 0;

    while (appletMainLoop()) {
        uint32_t frameStart = SDL_GetTicks();
        padUpdate(&pad);
        u64 kDown = padGetButtonsDown(&pad);
        u64 kHeld = padGetButtons(&pad);

        // --- 1. STATE & INPUT ---
        if (kDown & HidNpadButton_B && gameState != GAMEOVER) 
            gameState = (gameState == PLAY) ? MENU_UPGRADE : PLAY;

        if (gameState == PLAY) {
            // Hotbar Logic
            if (kDown & HidNpadButton_Plus) selIdx = (selIdx + 1) % 4;
            if (kDown & HidNpadButton_Minus) selIdx = (selIdx - 1 < 0) ? 3 : selIdx - 1;

            // Movement
            auto processAxis = [&](u64 neg, u64 pos, int &coord, int &timer, int maxVal) {
                if (kHeld & neg) { timer++; if (timer == 1 || (timer > 12 && timer % 4 == 0)) coord--; }
                else if (kHeld & pos) { timer++; if (timer == 1 || (timer > 12 && timer % 4 == 0)) coord++; }
                else { timer = 0; }
                coord = std::clamp(coord, 0, maxVal - 1);
            };
            processAxis(HidNpadButton_AnyLeft | HidNpadButton_StickLLeft, HidNpadButton_AnyRight | HidNpadButton_StickLRight, gridX, hTX, COLS);
            processAxis(HidNpadButton_AnyUp | HidNpadButton_StickLUp, HidNpadButton_AnyDown | HidNpadButton_StickLDown, gridY, hTY, ROWS);

            // Buy (A)
            if (kDown & HidNpadButton_A) {
                if (mapGrid[gridY][gridX] == 0 && money >= shop[selIdx].cost) {
                    towers.push_back({gridX, gridY, shop[selIdx].type, shop[selIdx].dmg, shop[selIdx].rng, shop[selIdx].rate, 0, shop[selIdx].cost, (int)(shop[selIdx].cost*0.6)});
                    mapGrid[gridY][gridX] = 2; 
                    money -= shop[selIdx].cost;
                }
            }

            // Sell (Y) - Gives back 80%
            if (kDown & HidNpadButton_Y) {
                for (size_t i = 0; i < towers.size(); i++) {
                    if (towers[i].col == gridX && towers[i].row == gridY) {
                        money += (int)(towers[i].totalInvested * 0.8f);
                        mapGrid[gridY][gridX] = 0;
                        towers.erase(towers.begin() + i);
                        break;
                    }
                }
            }

            if (kDown & HidNpadButton_X && !inWave) { inWave = true; waveNum++; waveTimer = 0; }
        } 
        else if (gameState == MENU_UPGRADE) {
            // Upgrade with "+" while menu is open
            if (kDown & HidNpadButton_Plus) {
                for (auto &t : towers) {
                    if (t.col == gridX && t.row == gridY && money >= t.upgradeCost) {
                        money -= t.upgradeCost;
                        t.totalInvested += t.upgradeCost;
                        t.damage *= 1.5;
                        t.upgradeCost *= 1.8;
                        gameState = PLAY; 
                    }
                }
            }
        }

        // --- 2. LOGIC (Zombies/Bullets/Cleanup) ---
        // [Logic remains same as v1.7...]
        if (inWave) {
            waveTimer++;
            if (waveTimer % 45 == 0 && waveTimer < (200 + waveNum * 60)) {
                float hp = 100.0f + (waveNum * 40.0f);
                zombies.push_back({(float)waypoints[0].first * CELL, (float)waypoints[0].second * CELL, 1, hp, hp, true});
            }
            for (auto &z : zombies) {
                if (!z.active) continue;
                float tx = waypoints[z.targetWP].first * CELL, ty = waypoints[z.targetWP].second * CELL;
                float dx = tx - z.x, dy = ty - z.y, dist = sqrt(dx*dx + dy*dy);
                if (dist < 5.0f) {
                    z.targetWP++;
                    if ((size_t)z.targetWP >= waypoints.size()) { z.active = false; lives--; if(lives<=0) gameState=GAMEOVER; }
                } else { z.x += (dx/dist)*2.2f; z.y += (dy/dist)*2.2f; }
            }
            for (auto &b : bullets) {
                if (!b.active) continue;
                b.x += b.dx; b.y += b.dy;
                if (b.x < 0 || b.x > SCREEN_W || b.y < 0 || b.y > SCREEN_H) b.active = false;
                for (auto &z : zombies) {
                    if (z.active && hypot(z.x+20 - b.x, z.y+20 - b.y) < 20) {
                        z.hp -= b.damage; b.active = false;
                        if (z.hp <= 0) { z.active = false; money += 35; }
                        break;
                    }
                }
            }
            for (auto &t : towers) {
                t.timer++;
                if (t.timer >= t.fireRate) {
                    for (auto &z : zombies) {
                        if (z.active && hypot((t.col*CELL+20)-(z.x+20), (t.row*CELL+20)-(z.y+20)) < t.range) {
                            float angle = atan2((z.y+20) - (t.row*CELL+20), (z.x+20) - (t.col*CELL+20));
                            bullets.push_back({(float)t.col*CELL+20, (float)t.row*CELL+20, (float)cos(angle)*12.0f, (float)sin(angle)*12.0f, t.damage, true});
                            t.timer = 0; break;
                        }
                    }
                }
            }
            zombies.erase(std::remove_if(zombies.begin(), zombies.end(), [](const Zombie& z){ return !z.active; }), zombies.end());
            bullets.erase(std::remove_if(bullets.begin(), bullets.end(), [](const Bullet& b){ return !b.active; }), bullets.end());
            if (zombies.empty() && waveTimer > 300) inWave = false;
        }

        // --- 3. RENDERING ---
        SDL_SetRenderDrawColor(renderer, 10, 10, 15, 255); SDL_RenderClear(renderer);

        // Grid Drawing... (as before)
        for(int r=0; r<ROWS; r++) for(int c=0; c<COLS; c++) {
            SDL_Rect rect = {c*CELL, r*CELL, CELL, CELL};
            if(mapGrid[r][c] == 1) SDL_SetRenderDrawColor(renderer, 50, 50, 60, 255);
            else if(mapGrid[r][c] == 2) SDL_SetRenderDrawColor(renderer, 40, 40, 90, 255);
            else SDL_SetRenderDrawColor(renderer, 20, 30, 20, 255);
            SDL_RenderFillRect(renderer, &rect);
        }

        // Entities... (Towers, Zombies, Bullets)
        for(auto& z : zombies) {
            SDL_Rect zr = {(int)z.x+8, (int)z.y+8, 24, 24};
            SDL_SetRenderDrawColor(renderer, 0, 200, 0, 255); SDL_RenderFillRect(renderer, &zr);
            SDL_Rect bBg = {(int)z.x+5, (int)z.y, 30, 4}; SDL_SetRenderDrawColor(renderer, 100,0,0,255); SDL_RenderFillRect(renderer, &bBg);
            SDL_Rect bFg = {(int)z.x+5, (int)z.y, (int)(30 * (z.hp/z.maxHp)), 4}; SDL_SetRenderDrawColor(renderer, 0,255,0,255); SDL_RenderFillRect(renderer, &bFg);
        }
        for(auto& t : towers) {
            SDL_Rect tr = {t.col*CELL+4, t.row*CELL+4, 32, 32};
            TowerDef d = shop[t.type-1];
            SDL_SetRenderDrawColor(renderer, d.r, d.g, d.b, 255); SDL_RenderFillRect(renderer, &tr);
        }
        for(auto& b : bullets) {
            SDL_Rect br = {(int)b.x-2, (int)b.y-2, 5, 5};
            SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255); SDL_RenderFillRect(renderer, &br);
        }

        // UI: MONEY PANEL (Top Right)
        SDL_Rect mBox = {1050, 20, 200, 50};
        SDL_SetRenderDrawColor(renderer, 20, 20, 30, 200); SDL_RenderFillRect(renderer, &mBox);
        SDL_SetRenderDrawColor(renderer, 255, 215, 0, 255); SDL_RenderDrawRect(renderer, &mBox);
        SDL_Rect mFill = {1060, 35, (money / 10), 15}; // Visual bar for money
        SDL_RenderFillRect(renderer, &mFill);

        // UI: HOTBAR (Bottom Middle)
        SDL_Rect hotbar = {340, 630, 600, 80};
        SDL_SetRenderDrawColor(renderer, 30, 30, 40, 220); SDL_RenderFillRect(renderer, &hotbar);
        for(int i=0; i<4; i++) {
            SDL_Rect s = {360 + (i*145), 640, 50, 50};
            SDL_SetRenderDrawColor(renderer, shop[i].r, shop[i].g, shop[i].b, 255);
            SDL_RenderFillRect(renderer, &s);
            // Cost indicator (Small bar under tower)
            SDL_Rect cBar = {360 + (i*145), 695, (shop[i].cost / 10), 5};
            SDL_SetRenderDrawColor(renderer, 255, 255, 255, 150); SDL_RenderFillRect(renderer, &cBar);
            if(i == selIdx) { SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255); SDL_RenderDrawRect(renderer, &s); }
        }

        // UI: Health
        SDL_Rect hbO = {538, 18, 204, 34}; SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255); SDL_RenderDrawRect(renderer, &hbO);
        SDL_Rect hbI = {540, 20, lives * 20, 30}; SDL_SetRenderDrawColor(renderer, 200, 0, 0, 255); SDL_RenderFillRect(renderer, &hbI);

        // Upgrade Overlay
        if (gameState == MENU_UPGRADE) {
            SDL_Rect m = {440, 260, 400, 100};
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 240); SDL_RenderFillRect(renderer, &m);
            SDL_SetRenderDrawColor(renderer, 0, 255, 255, 255); SDL_RenderDrawRect(renderer, &m);
        }

        SDL_Rect cur = {gridX*CELL, gridY*CELL, CELL, CELL};
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 150); SDL_RenderDrawRect(renderer, &cur);

        SDL_RenderPresent(renderer);
        int frameTime = SDL_GetTicks() - frameStart;
        if (16 > frameTime) SDL_Delay(16 - frameTime);
    }
    SDL_Quit(); return 0;
}