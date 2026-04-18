# Lunar Tower Defense (Switch Homebrew)

A fast-paced, grid-based Tower Defense game built for the Nintendo Switch using **C++**, **SDL2**, and **libnx**. 

## 🚀 Features
* **Performance Optimized:** Capped at 60 FPS with smooth input handling.
* **Dynamic Wave System:** Enemies scale in health and quantity as the game progresses.
* **Economy System:** Earn money by defeating enemies, spend it on towers or upgrades, and sell towers for an 80% refund.
* **Upgrade Menu:** A dedicated "Pause" state to boost tower damage and range.
* **Visual Feedback:** Projectile-based combat (bullets), enemy health bars, and a persistent HUD.
* **Switch Specific Controls:** Native support for Joy-Cons and Pro Controllers, including "Hold-to-Scroll" grid navigation.

## 🎮 Controls

### Play State
| Button | Action |
| :--- | :--- |
| **D-Pad / Left Stick** | Move Grid Cursor (Hold to scroll quickly) |
| **A** | Buy/Place selected Tower |
| **Y** | Sell Tower under cursor (80% refund) |
| **X** | Start Next Wave |
| **B** | Open Upgrade Menu |
| **+ / -** | Cycle through Tower Hotbar |

### Upgrade Menu (B to Open)
| Button | Action |
| :--- | :--- |
| **+** | Upgrade Tower under cursor |
| **B** | Close Menu / Cancel |

## 🛠️ Tower Types
1.  **Blue (Basic):** Balanced damage and speed.
2.  **Red (Sniper):** High damage, long range, slow fire rate.
3.  **Purple (Rapid):** Low damage but extremely fast firing.
4.  **Gold (Heavy):** Massive damage and AOE-style impact.

## 📦 Building from Source
Ensure you have **devkitPro** and the **Switch-SDL2** libraries installed.

1.  Clone the repository.
2.  Run the provided build script:
    ```bash
    ./build.sh
    ```
3.  Load the resulting `.nro` file onto your Switch via Homebrew Menu or run in **Ryujinx/yuzu**.

## 📝 Project Structure
* `src/main.cpp`: The core game engine, logic, and rendering loop.
* `Makefile`: Build instructions for the devkitA64 toolchain.
* `build.sh`: Convenient script for cleaning and compiling.

## ⚖️ License
This project is open-source and intended for educational/homebrew use.