#pragma once

// DualghettiKart: shows the settings menu on the bottom screen instead of over the race.
// Ported from Dualkinian (soh/soh/Enhancements/DualScreenHUD/DuoBottomMenu.h).
//
// The menu is drawn in its own ImGui context sized to the bottom screen, rendered into a GL texture, and
// presented by DualScreen_PresentFrame. Touch on the bottom screen and controller buttons drive it.

#include <functional>

#define CVAR_DUO_MENU_ON_BOTTOM "gDuo.MenuOnBottom"
#define CVAR_DUO_MENU_SWAP_AB "gDuo.MenuSwapAB"

struct DuoBottomMenuHooks {
    std::function<void()> draw;         // draws the menu (inside the bottom-screen ImGui context)
    std::function<void()> close;        // hides the menu
    std::function<void(int, int)> step; // (top tab step, sidebar section step), each -1/0/+1
};

// Draws the menu on the bottom screen using `hooks`. Returns false (and draws nothing) when no secondary
// display is attached or the option is off, in which case the caller draws the menu normally.
bool DuoBottomMenu_Draw(const DuoBottomMenuHooks& hooks);

// Call every frame. Keeps controller input from reaching the game while the menu is on the bottom screen.
void DuoBottomMenu_UpdateGameInputBlock(bool menuVisible);

// Whether to mark the first option of the settings column as ImGui's default nav focus (Menu.cpp).
bool DuoBottomMenu_WantsDefaultFocus();

// Sets the larger default menu scale once (Settings > Dual Screen registration calls it).
void DuoBottomMenu_ApplyDefaultMenuScale();
