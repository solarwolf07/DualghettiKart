// DualghettiKart: draws the bottom screen into its off-screen framebuffer (see DualScreen.h).
//
// Layout (320x240, 4:3):
//   +---------------------------+--------------+
//   |                           | 1 [face] 2/3 |
//   |   course map, with every  | 2 [face] 2/3 |
//   |   racer at their live     |  ... (1-8)   |
//   |   position                |              |
//   +---------------------------+--------------+
//   | LAP 2/3      0'45"12      | lap splits   |
//   +---------------------------+--------------+
//
// Time Trials: the standings column only has one racer, so the space under it shows how far ahead (green -)
// or behind (red +) of your record you are at each lap line, and the final total against your record. Times
// that beat a record flash in the game's own rainbow colours, as on the vanilla HUD.
//
// All art comes from the player's own mk64.o2r (resource paths), the same textures the game's HUD uses.
// Game state is only read, never written.
#include <stdio.h>
#include <libultraship.h>
#include <libultra/gbi.h>
#include <align_asset_macro.h>
#include <macros.h>
#include <defines.h>
#include <common_structs.h>
#include <mk64.h>
#include <assets/textures/common_data.h>
#include "main.h"
#include "code_800029B0.h"
#include "code_80005FD0.h"
#include "code_80057C60.h"
#include "update_objects.h"
#include "port/Game.h"
#include "save.h"
#include "DualScreen.h"

// Defined in render_objects.c (8x8 RGBA16 character faces used on the minimap).
extern char* common_texture_minimap_progress[];

enum DuoTexKind { DUO_TEX_RGBA16, DUO_TEX_I4, DUO_TEX_CI8 };

// Map and racer icon areas.
#define MAP_X0 4
#define MAP_Y0 4
#define MAP_X1 196
#define MAP_Y1 192
#define COL_X0 200
#define COL_X1 316
#define ROW_H 23
#define SPLITS_Y 194

#define DIGIT_W 8
#define DIGIT_H 16
#define DIGIT_APOSTROPHE 10
#define DIGIT_QUOTE 11

// ---- Drawing helpers (native 320x240 coordinates of the bottom-screen buffer) ----

static Gfx* DuoRect(Gfx* gfx, s32 x0, s32 y0, s32 x1, s32 y1, u8 r, u8 g, u8 b, u8 a) {
    gDPPipeSync(gfx++);
    gDPSetCycleType(gfx++, G_CYC_1CYCLE);
    gDPSetRenderMode(gfx++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    gDPSetCombineMode(gfx++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);
    gDPSetPrimColor(gfx++, 0, 0, r, g, b, a);
    gDPFillRectangle(gfx++, x0, y0, x1, y1);
    return gfx;
}

// Draws texels [srcX, srcX + srcW) x [0, texH) of `tex` into [x0,x1) x [y0,y1), tinted by r,g,b,a
// (colour = texel * tint). `mirror` flips it horizontally (texW must be a power of two, as for the game's own
// mirrored minimap). `tlut` is the palette for DUO_TEX_CI8.
static Gfx* DuoTex(Gfx* gfx, const void* tex, const void* tlut, s32 kind, s32 texW, s32 texH, s32 srcX, s32 srcW,
                   f32 x0, f32 y0, f32 x1, f32 y1, u8 r, u8 g, u8 b, u8 a, s32 pointFilter, s32 mirror) {
    s32 dsdx;
    s32 dtdy;
    s32 cms = G_TX_NOMIRROR | G_TX_CLAMP;
    s32 masks = G_TX_NOMASK;
    s32 s0 = srcX;

    if (tex == NULL || x1 <= x0 || y1 <= y0 || srcW <= 0 || texH <= 0) {
        return gfx;
    }
    if (mirror) {
        // Same trick as the game's mirrored minimap (func_800450C8): mirror-wrap on S, start one width in.
        s32 log2w = 0;
        while ((1 << log2w) < texW) {
            log2w++;
        }
        cms = G_TX_MIRROR | G_TX_WRAP;
        masks = log2w;
        s0 = texW + srcX;
    }
    dsdx = (s32) ((srcW * 1024.0f) / (x1 - x0));
    dtdy = (s32) ((texH * 1024.0f) / (y1 - y0));

    gDPPipeSync(gfx++);
    gDPSetCycleType(gfx++, G_CYC_1CYCLE);
    gDPSetRenderMode(gfx++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    gDPSetTextureFilter(gfx++, pointFilter ? G_TF_POINT : G_TF_BILERP);
    gDPSetTexturePersp(gfx++, G_TP_NONE);
    gDPSetCombineMode(gfx++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
    gDPSetPrimColor(gfx++, 0, 0, r, g, b, a);
    switch (kind) {
        case DUO_TEX_I4:
            gDPSetTextureLUT(gfx++, G_TT_NONE);
            gDPLoadTextureBlock_4b(gfx++, tex, G_IM_FMT_I, texW, texH, 0, cms, G_TX_NOMIRROR | G_TX_CLAMP,
                                   masks, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
            break;
        case DUO_TEX_CI8:
            gDPSetTextureLUT(gfx++, G_TT_RGBA16);
            gDPLoadTLUT_pal256(gfx++, tlut);
            gDPLoadTextureBlock(gfx++, tex, G_IM_FMT_CI, G_IM_SIZ_8b, texW, texH, 0, cms,
                                G_TX_NOMIRROR | G_TX_CLAMP, masks, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
            break;
        default:
            gDPSetTextureLUT(gfx++, G_TT_NONE);
            gDPLoadTextureBlock(gfx++, tex, G_IM_FMT_RGBA, G_IM_SIZ_16b, texW, texH, 0, cms,
                                G_TX_NOMIRROR | G_TX_CLAMP, masks, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
            break;
    }
    gSPTextureRectangle(gfx++, (s32) (x0 * 4.0f), (s32) (y0 * 4.0f), (s32) (x1 * 4.0f), (s32) (y1 * 4.0f),
                        G_TX_RENDERTILE, s0 << 5, 0, dsdx, dtdy);
    gDPPipeSync(gfx++);
    gDPSetTextureLUT(gfx++, G_TT_NONE);
    return gfx;
}

// One glyph from the HUD timer digit strip (0-9, ', "), 8x16 texels each.
static Gfx* DuoGlyph(Gfx* gfx, s32 glyph, f32 x, f32 y, f32 scale, u8 r, u8 g, u8 b, u8 a) {
    return DuoTex(gfx, common_texture_hud_normal_digit, NULL, DUO_TEX_RGBA16, 104, 16, glyph * DIGIT_W, DIGIT_W, x,
                  y, x + DIGIT_W * scale, y + DIGIT_H * scale, r, g, b, a, 1, 0);
}

// A time in centiseconds as 0'00"00, the same way the game's HUD timer splits it (func_8004F6D0).
static Gfx* DuoTime(Gfx* gfx, u32 centiseconds, f32 x, f32 y, f32 scale, u8 r, u8 g, u8 b, u8 a) {
    s32 glyphs[8];
    s32 t = (centiseconds >= 599999) ? 599999 : (s32) centiseconds;
    s32 i;

    glyphs[0] = t / 60000;
    t %= 60000;
    glyphs[1] = t / 6000;
    t %= 6000;
    glyphs[2] = DIGIT_APOSTROPHE;
    glyphs[3] = t / 1000;
    t %= 1000;
    glyphs[4] = t / 100;
    t %= 100;
    glyphs[5] = DIGIT_QUOTE;
    glyphs[6] = t / 10;
    glyphs[7] = t % 10;

    // Skip the leading tens-of-minutes zero, like most race timers: 0'45"12.
    for (i = (glyphs[0] == 0) ? 1 : 0; i < 8; i++) {
        gfx = DuoGlyph(gfx, glyphs[i], x, y, scale, r, g, b, a);
        x += DIGIT_W * scale;
    }
    return gfx;
}

static s32 DuoClampCharacter(s32 characterId) {
    return (characterId >= 0 && characterId < 8) ? characterId : 0;
}

static Gfx* DuoPortrait(Gfx* gfx, s32 characterId, f32 x, f32 y, f32 size, u8 a) {
    characterId = DuoClampCharacter(characterId);
    return DuoTex(gfx, gPortraitTextures[characterId], gPortraitTLUTs[characterId], DUO_TEX_CI8, 32, 32, 0, 32, x,
                  y, x + size, y + size, 255, 255, 255, a, 0, 0);
}

// The game's record-beating rainbow (cycled every frame in code_80057C60.c, used by print_timer_rainbow).
// The vanilla combiner shows texel/2 + colour/2; tinting white digits with 127 + colour/2 gives the same.
static Gfx* DuoRainbowTime(Gfx* gfx, u32 centiseconds, f32 x, f32 y, f32 scale) {
    return DuoTime(gfx, centiseconds, x, y, scale, (u8) (127 + (D_801656C0 & 0x7F)), (u8) (127 + (D_801656D0 & 0x7F)),
                   (u8) (127 + (D_801656E0 & 0x7F)), 255);
}

// A signed time difference in centiseconds, modern-Mario-Kart style: -0"84 (ahead, green), +1"12 (behind,
// red), +1'02"34 past a minute.
static Gfx* DuoTimeDiff(Gfx* gfx, s32 diff, f32 x, f32 y, f32 scale) {
    s32 glyphs[8];
    s32 count = 0;
    s32 t = (diff < 0) ? -diff : diff;
    u8 r = 255, g = 255, b = 255;
    f32 bar = 6.0f * scale;
    s32 i;

    if (diff < 0) {
        r = 80, g = 235, b = 100;
    } else if (diff > 0) {
        r = 255, g = 90, b = 70;
    }
    if (t > 599999) {
        t = 599999;
    }

    // Sign, drawn as bars (the HUD digit font has no + or -).
    if (diff != 0) {
        f32 cy = y + 8.0f * scale;
        gfx = DuoRect(gfx, (s32) (x + 1), (s32) (cy - 1), (s32) (x + 1 + bar), (s32) (cy + 1), r, g, b, 255);
        if (diff > 0) {
            f32 cx = x + 1 + bar / 2;
            gfx = DuoRect(gfx, (s32) (cx - 1), (s32) (cy - bar / 2), (s32) (cx + 1), (s32) (cy + bar / 2), r, g, b,
                          255);
        }
    }
    x += bar + 3;

    if (t >= 6000) {
        if (t >= 60000) {
            glyphs[count++] = t / 60000;
        }
        glyphs[count++] = (t / 6000) % 10;
        glyphs[count++] = DIGIT_APOSTROPHE;
        glyphs[count++] = (t / 1000) % 6;
    } else if (t >= 1000) {
        glyphs[count++] = t / 1000;
    }
    glyphs[count++] = (t / 100) % 10;
    glyphs[count++] = DIGIT_QUOTE;
    glyphs[count++] = (t / 10) % 10;
    glyphs[count++] = t % 10;

    for (i = 0; i < count; i++) {
        gfx = DuoGlyph(gfx, glyphs[i], x, y, scale, r, g, b, 255);
        x += DIGIT_W * scale;
    }
    return gfx;
}

// ---- Time Trial record comparison (player 1) ----
//
// The game's save keeps each course's record total and best lap, but not the lap splits of the record run.
// So when a run sets a new course record, its splits (time at each lap line) are kept in DualghettiKart's own
// settings (gDuo.TTSplits.*); the game's save data is never written. They only count while their total still
// equals the course's current record. Without them, each lap is compared with the best-lap record instead.

#define DUO_NO_RECORD 600000 // an empty record slot (100 minutes, D_800F2E60 in save.c)

static u32 sPbTotal;     // course record at race start, or 0
static u32 sPbLap;       // best-lap record at race start, or 0
static u32 sPbSplits[3]; // time at each lap line of the record run, when known
static s32 sPbSplitsValid;
static s32 sPbSaved; // this run's splits were saved (new record)

static void DuoPbKey(char* buf, size_t size, s32 lap) {
    snprintf(buf, size, "gDuo.TTSplits.Cup%d.Track%d.Lap%d", (s32) GetCupIndex(), (s32) GetCupCursorPosition(),
             lap + 1);
}

static void DuoUpdateRecordComparison(void) {
    hud_player* hud = &playerHUD[PLAYER_ONE];
    char key[64];
    s32 i;

    if (hud->lapCount == 0) {
        // Until the first lap line, (re)load what this run is compared with. D_80165648 is the course record,
        // read when the race was set up; the save's best lap only changes when a run ends.
        u32 lap = (u32) func_800B4F2C() & 0xFFFFF;
        sPbTotal = (D_80165648 < DUO_NO_RECORD) ? D_80165648 : 0;
        sPbLap = (lap < DUO_NO_RECORD) ? lap : 0;
        sPbSplitsValid = 0;
        sPbSaved = 0;
        if (sPbTotal != 0) {
            sPbSplitsValid = 1;
            for (i = 0; i < 3; i++) {
                DuoPbKey(key, sizeof(key), i);
                sPbSplits[i] = (u32) CVarGetInteger(key, 0);
                if (sPbSplits[i] == 0 || (i > 0 && sPbSplits[i] <= sPbSplits[i - 1])) {
                    sPbSplitsValid = 0;
                }
            }
            if (sPbSplits[2] != sPbTotal) {
                sPbSplitsValid = 0;
            }
        }
    } else if (hud->lapCount >= 3 && !sPbSaved && D_801657E5 != 0) {
        // New course record (the game's own flag, which also makes its timer flash): keep its splits.
        for (i = 0; i < 3; i++) {
            DuoPbKey(key, sizeof(key), i);
            CVarSetInteger(key, (s32) hud->lapCompletionTimes[i]);
        }
        CVarSave();
        sPbSaved = 1;
    }
}

static Gfx* DuoDrawRecordComparison(Gfx* gfx) {
    hud_player* hud = &playerHUD[PLAYER_ONE];
    s32 lapsDone = hud->lapCount;
    f32 x = COL_X0 + 6;
    f32 y0 = 4 + ROW_H + 8;
    f32 y;
    s32 i;

    if (sPbTotal == 0 && sPbLap == 0) {
        return gfx; // no record yet on this course
    }

    // One row per lap line: the difference appears as you cross it.
    for (i = 0; i < 3; i++) {
        y = y0 + i * 24;
        gfx = DuoGlyph(gfx, i + 1, x, y, 1.0f, (i < lapsDone) ? 160 : 90, (i < lapsDone) ? 200 : 100,
                       (i < lapsDone) ? 255 : 120, 255);
        if (i < lapsDone && i < 3) {
            if (sPbSplitsValid) {
                gfx = DuoTimeDiff(gfx, (s32) hud->lapCompletionTimes[i] - (s32) sPbSplits[i], x + 16, y, 1.0f);
            } else if (sPbLap != 0) {
                gfx = DuoTimeDiff(gfx, (s32) hud->lapDurations[i] - (s32) sPbLap, x + 16, y, 1.0f);
            }
        }
    }

    // TOTAL: the final time against the course record.
    y = y0 + 3 * 24 + 8;
    gfx = DuoTex(gfx, common_texture_hud_total_time, NULL, DUO_TEX_RGBA16, 32, 16, 0, 32, x - 2, y, x + 30, y + 16,
                 255, 255, 255, 255, 1, 0);
    if (lapsDone >= 3 && sPbTotal != 0) {
        gfx = DuoTimeDiff(gfx, (s32) hud->lapCompletionTimes[2] - (s32) sPbTotal, x + 34, y, 1.0f);
    }
    return gfx;
}

// ---- Race screen ----

// Which players are in the race, in standings order (best first). Returns the count.
static s32 DuoRaceOrder(s32* order) {
    s32 count = 0;
    s32 i;

    switch (gModeSelection) {
        case GRAND_PRIX:
        case VERSUS: {
            s32 racers = (gModeSelection == GRAND_PRIX) ? D_8018D158 : gPlayerCountSelection1;
            if (racers > 8) {
                racers = 8;
            }
            for (i = 0; i < racers; i++) {
                s32 playerId = gGPCurrentRacePlayerIdByRank[i];
                if (playerId >= 0 && playerId < 8 && (gPlayers[playerId].type & PLAYER_EXISTS)) {
                    order[count++] = playerId;
                }
            }
            break;
        }
        case TIME_TRIALS:
            order[count++] = 0;
            break;
        case BATTLE:
            for (i = 0; i < gPlayerCountSelection1 && i < 8; i++) {
                if (gPlayers[i].type & PLAYER_EXISTS) {
                    order[count++] = i;
                }
            }
            break;
    }
    return count;
}

static Gfx* DuoMapIcon(Gfx* gfx, const MinimapProps* map, f32 mapX, f32 mapY, f32 k, s32 playerId, s32 isGhost) {
    Player* player = &gPlayers[playerId];
    s32 isHuman = (player->type & PLAYER_HUMAN) != 0 && !isGhost;
    f32 size = isHuman ? 14.0f : 11.0f;
    // Same placement as draw_minimap_character, in the map texture's own coordinates.
    f32 x = mapX + (map->PlayerX + player->pos[0] * map->PlayerScaleFactor) * k;
    f32 y = mapY + (map->PlayerY + player->pos[2] * map->PlayerScaleFactor) * k;

    if (isHuman) {
        // Player 1 gets a yellow frame, other humans a white one.
        u8 shade = (playerId == 0) ? 0 : 255;
        gfx = DuoRect(gfx, (s32) (x - size / 2 - 2), (s32) (y - size / 2 - 2), (s32) (x + size / 2 + 2),
                      (s32) (y + size / 2 + 2), 255, 255, shade, 255);
    }
    return DuoTex(gfx, common_texture_minimap_progress[DuoClampCharacter(player->characterId)], NULL,
                  DUO_TEX_RGBA16, 8, 8, 0, 8, x - size / 2, y - size / 2, x + size / 2, y + size / 2, 255, 255, 255,
                  isGhost ? 120 : 255, 1, 0);
}

static Gfx* DuoDrawMap(Gfx* gfx, const s32* order, s32 count) {
    Properties* props = CM_GetProps();
    const MinimapProps* map;
    f32 k;
    f32 mapW;
    f32 mapH;
    f32 mapX;
    f32 mapY;
    s32 i;

    if (props == NULL) {
        return gfx;
    }
    map = &props->Minimap;
    if (map->Texture == NULL || map->Width <= 0 || map->Height <= 0) {
        return gfx;
    }

    // Largest scale that fits the panel, keeping the map's shape.
    k = (MAP_X1 - MAP_X0 - 16) / (f32) map->Width;
    if ((MAP_Y1 - MAP_Y0 - 16) / (f32) map->Height < k) {
        k = (MAP_Y1 - MAP_Y0 - 16) / (f32) map->Height;
    }
    mapW = map->Width * k;
    mapH = map->Height * k;
    mapX = MAP_X0 + ((MAP_X1 - MAP_X0) - mapW) / 2;
    mapY = MAP_Y0 + ((MAP_Y1 - MAP_Y0) - mapH) / 2;

    gfx = DuoTex(gfx, map->Texture, NULL, DUO_TEX_I4, map->Width, map->Height, 0, map->Width, mapX, mapY,
                 mapX + mapW, mapY + mapH, map->Colour.r, map->Colour.g, map->Colour.b, 255, 0, gIsMirrorMode != 0);

    if (gModeSelection != BATTLE) {
        f32 fx = mapX + (map->PlayerX + map->FinishlineX) * k;
        f32 fy = mapY + (map->PlayerY + map->FinishlineY) * k;
        gfx = DuoTex(gfx, common_texture_minimap_finish_line, NULL, DUO_TEX_RGBA16, 8, 8, 0, 8, fx - 6, fy - 6,
                     fx + 6, fy + 6, 255, 255, 255, 255, 1, 0);
    }

    // Time Trials: ghosts first, drawn faded.
    if (gModeSelection == TIME_TRIALS) {
        for (i = 1; i < 8; i++) {
            if ((gPlayers[i].type & PLAYER_EXISTS) &&
                (gPlayers[i].type & PLAYER_INVISIBLE_OR_BOMB) == PLAYER_INVISIBLE_OR_BOMB) {
                gfx = DuoMapIcon(gfx, map, mapX, mapY, k, i, 1);
            }
        }
    }
    // Back of the pack first, so leaders sit on top; then humans on top of everyone.
    for (i = count - 1; i >= 0; i--) {
        if (!(gPlayers[order[i]].type & PLAYER_HUMAN)) {
            gfx = DuoMapIcon(gfx, map, mapX, mapY, k, order[i], 0);
        }
    }
    for (i = count - 1; i >= 0; i--) {
        if (gPlayers[order[i]].type & PLAYER_HUMAN) {
            gfx = DuoMapIcon(gfx, map, mapX, mapY, k, order[i], 0);
        }
    }
    return gfx;
}

static Gfx* DuoDrawStandings(Gfx* gfx, const s32* order, s32 count) {
    s32 showRanks = (gModeSelection == GRAND_PRIX || gModeSelection == VERSUS);
    s32 showLaps = (gModeSelection != BATTLE);
    s32 i;

    for (i = 0; i < count && i < 8; i++) {
        s32 playerId = order[i];
        Player* player = &gPlayers[playerId];
        s32 y = 4 + i * ROW_H;

        if (player->type & PLAYER_HUMAN) {
            gfx = DuoRect(gfx, COL_X0, y, COL_X1, y + ROW_H - 1, 255, (playerId == 0) ? 210 : 255,
                          (playerId == 0) ? 40 : 255, 70);
        }
        if (showRanks) {
            gfx = DuoTex(gfx, common_texture_hud_type_C_rank_font[i], common_tlut_hud_type_C_rank_font, DUO_TEX_CI8,
                         16, 16, 0, 16, COL_X0 + 2, y + 3, COL_X0 + 18, y + 19, 255, 255, 255, 255, 0, 0);
        }
        gfx = DuoPortrait(gfx, player->characterId, COL_X0 + 22, y + 1, 21, 255);
        if (showLaps) {
            s32 lap = gLapCountByPlayerId[playerId];
            u8 dim = (lap >= 3) ? 140 : 255; // finished
            if (lap < 0) {
                lap = 0;
            }
            if (lap > 2) {
                lap = 2;
            }
            gfx = DuoTex(gfx, gHudLapTextures[lap], NULL, DUO_TEX_RGBA16, 32, 16, 0, 32, COL_X0 + 50, y + 4,
                         COL_X0 + 82, y + 20, dim, 255, dim, 255, 1, 0);
        }
    }
    return gfx;
}

// Lap counter and total time under the map, lap splits under the standings (player 1).
static Gfx* DuoDrawTimes(Gfx* gfx) {
    hud_player* hud = &playerHUD[PLAYER_ONE];
    s32 lapsDone = hud->lapCount;
    s32 lapShown = hud->alsoLapCount;
    s32 i;

    if (gModeSelection == BATTLE) {
        return gfx;
    }
    if (lapShown < 0) {
        lapShown = 0;
    }
    if (lapShown > 2) {
        lapShown = 2;
    }

    gfx = DuoTex(gfx, common_texture_hud_lap, NULL, DUO_TEX_RGBA16, 32, 8, 0, 32, MAP_X0 + 4, SPLITS_Y + 14,
                 MAP_X0 + 52, SPLITS_Y + 26, 255, 255, 255, 255, 1, 0);
    gfx = DuoTex(gfx, gHudLapTextures[lapShown], NULL, DUO_TEX_RGBA16, 32, 16, 0, 32, MAP_X0 + 54, SPLITS_Y + 8,
                 MAP_X0 + 102, SPLITS_Y + 32, 255, 255, 255, 255, 1, 0);
    if (gModeSelection == TIME_TRIALS && D_801657E5 != 0) {
        gfx = DuoRainbowTime(gfx, hud->someTimer, MAP_X0 + 108, SPLITS_Y + 10, 1.25f); // new course record
    } else {
        gfx = DuoTime(gfx, hud->someTimer, MAP_X0 + 108, SPLITS_Y + 10, 1.25f, 255, 255, 255, 255);
    }

    // Splits: finished laps in white, the current lap counting in yellow.
    for (i = 0; i < 3; i++) {
        f32 y = SPLITS_Y + 2 + i * 15;
        f32 x = COL_X0 + 4;
        if (i < lapsDone) {
            gfx = DuoGlyph(gfx, i + 1, x, y, 0.8125f, 160, 200, 255, 255);
            if (gModeSelection == TIME_TRIALS && D_80165658[i] != 0) {
                gfx = DuoRainbowTime(gfx, hud->lapDurations[i], x + 12, y, 0.8125f); // new best lap
            } else {
                gfx = DuoTime(gfx, hud->lapDurations[i], x + 12, y, 0.8125f, 255, 255, 255, 255);
            }
        } else if (i == lapsDone) {
            u32 current = hud->someTimer - hud->timeLastTouchedFinishLine;
            if (hud->someTimer < hud->timeLastTouchedFinishLine) {
                current = 0;
            }
            gfx = DuoGlyph(gfx, i + 1, x, y, 0.8125f, 160, 200, 255, 255);
            gfx = DuoTime(gfx, current, x + 12, y, 0.8125f, 255, 230, 60, 255);
        } else {
            gfx = DuoGlyph(gfx, i + 1, x, y, 0.8125f, 90, 100, 120, 255);
        }
    }
    return gfx;
}

static Gfx* DuoDrawRace(Gfx* gfx) {
    s32 order[8];
    s32 count = DuoRaceOrder(order);

    // Panels behind the map, the standings and the times.
    gfx = DuoRect(gfx, MAP_X0, MAP_Y0, MAP_X1, MAP_Y1, 0, 0, 0, 110);
    gfx = DuoRect(gfx, COL_X0, MAP_Y0, COL_X1, MAP_Y1, 0, 0, 0, 110);
    gfx = DuoRect(gfx, MAP_X0, SPLITS_Y, MAP_X1, DUO_SCREEN_HEIGHT - 4, 0, 0, 0, 110);
    gfx = DuoRect(gfx, COL_X0, SPLITS_Y, COL_X1, DUO_SCREEN_HEIGHT - 4, 0, 0, 0, 110);

    gfx = DuoDrawMap(gfx, order, count);
    gfx = DuoDrawStandings(gfx, order, count);
    gfx = DuoDrawTimes(gfx);
    if (gModeSelection == TIME_TRIALS) {
        DuoUpdateRecordComparison();
        gfx = DuoDrawRecordComparison(gfx);
    }
    return gfx;
}

// ---- Menus: the eight racers' portraits ----

static Gfx* DuoDrawIdle(Gfx* gfx) {
    s32 i;
    for (i = 0; i < 8; i++) {
        f32 x = 16 + i * 37;
        gfx = DuoRect(gfx, (s32) x - 2, 102, (s32) x + 34, 138, 0, 0, 0, 110);
        gfx = DuoPortrait(gfx, i, x, 104, 32, 255);
    }
    return gfx;
}

void DuoBottomScreen_Draw(Gfx** gfxp) {
    Gfx* gfx;
    s32 fb;

    // The podium ceremony and credits end their own display lists before this runs.
    if (!DualScreen_IsActive() || gGamestate == ENDING || gGamestate == CREDITS_SEQUENCE) {
        DualScreen_SetFrameContent(0);
        return;
    }
    fb = DualScreen_GetFrameBufferId();
    if (fb < 0) {
        DualScreen_SetFrameContent(0);
        return;
    }

    gfx = *gfxp;
    DualScreen_BeginPass();
    gsSPSetFB(gfx++, fb);
    gDPPipeSync(gfx++);
    gDPSetScissor(gfx++, G_SC_NON_INTERLACE, 0, 0, DUO_SCREEN_WIDTH, DUO_SCREEN_HEIGHT);
    gSPClearGeometryMode(gfx++, G_ZBUFFER);

    // Opaque backdrop (the buffer is not cleared between frames).
    gfx = DuoRect(gfx, 0, 0, DUO_SCREEN_WIDTH, DUO_SCREEN_HEIGHT, 14, 16, 34, 255);

    if (gGamestate == RACING) {
        gfx = DuoDrawRace(gfx);
    } else {
        gfx = DuoDrawIdle(gfx);
    }

    gDPPipeSync(gfx++);
    gsSPResetFB(gfx++);
    gDPSetScissor(gfx++, G_SC_NON_INTERLACE, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    DualScreen_EndPass();

    *gfxp = gfx;
    DualScreen_SetFrameContent(1);
}
