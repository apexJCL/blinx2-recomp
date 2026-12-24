/*
 * fdm_logic.h - the fdm mod's speed factor (fdm_mod.c; openspec change
 * b2-full-diagonal-movement), apart from the guest so scripts/test_fdm.py
 * can check it.
 *
 * The walk's speed is s = (min(L, 1) - dz) / (1 - dz) times the table's
 * max (0x17C91F to 0x17D301). fdm_factor is the unclamped s over the
 * clamped one: 1 at or below full length, (L - dz) / (1 - dz) above it,
 * with L at most a square stick's corner, sqrt(2), where it is 1.690 at
 * the walk's 0.4 deadzone (BLiNX 1's ratio).
 *
 * fdm_live_pad says whether the walk's pad pointer is one of the four live
 * pads (base = [0xADC794], 0x1E4 bytes each), the only input the mod
 * unclamps (fdm_mod.c has the other sources).
 *
 * fdm_axis is the pad read's per-axis step (pad_poll, sub_0021C290): the
 * raw sThumb (pad +0x0A, +0x0C for the left stick) as (v + 0.5) / 32767.5,
 * and 0 below the deadzone, with no rescale. The game's deadzone is 0.4
 * (0x3DED60); BLiNX 1's read (sub_00076E20) has 0.25. The pad record's
 * floats (+0x14, +0x18) and the walk's x and y hold that read cut to
 * hundredths, toward zero (a Mac run's pad record held 0.70 for a raw
 * 23170, 0.7071; the code that cuts is not found), so fdm_axis cuts its
 * 0.25 read the same way.
 *
 * fdm_walk_stick gives the walk BLiNX 1's read of the left stick (openspec
 * change fdm-forgiveness): only when the walk's x and y are the pad
 * record's own floats (else it leaves them), it squares the raw stick when
 * the toolkit has not, then reads it at 0.25.
 */
#ifndef CAT_FDM_LOGIC_H
#define CAT_FDM_LOGIC_H

#include <math.h>
#include <stdint.h>

#define FDM_L_MAX 1.41421356f
#define FDM_PAD_SIZE 0x1E4u
#define FDM_N_PADS 4u
#define FDM_PAD_LX 0x0Au                /* raw sThumbLX, sThumbLY: int16 */
#define FDM_PAD_LY 0x0Cu
#define FDM_DZ_GAME 0.4f
#define FDM_DZ_BLINX1 0.25f
#define FDM_PAD_FX 0x14u                /* the game's read: float LX, LY */
#define FDM_PAD_FY 0x18u
/* The walk copies the pad's floats, so they match exactly; a hundredth
 * apart is another value. */
#define FDM_MATCH 1e-6f
#define FDM_AXIS_SCALE 3.051804378628731e-05f   /* 0x3DF06C, 1 / 32767.5 */

static inline float fdm_factor(float x, float y, float dz)
{
    float l = sqrtf(x * x + y * y);

    /* NaN-safe: a stick or deadzone that is not a number stays stock. */
    if (!(l > 1.0f) || !(dz < 1.0f))
        return 1.0f;
    if (l > FDM_L_MAX)
        l = FDM_L_MAX;
    return (l - dz) / (1.0f - dz);
}

static inline int fdm_live_pad(uint32_t pad, uint32_t base)
{
    return base && pad >= base && pad - base < FDM_N_PADS * FDM_PAD_SIZE
           && (pad - base) % FDM_PAD_SIZE == 0;
}

static inline float fdm_axis(int16_t v, float dz)
{
    /* In float: the game runs the x87 at single precision (the walk's
     * full 32767 reads 1.00, player +0xAC 1.0), and in double the same
     * product is a hair under 1 and would cut to 0.99. */
    float f = ((float)v + 0.5f) * FDM_AXIS_SCALE;

    if (fabsf(f) < dz)
        return 0.0f;
    return (float)(int)(f * 100.0f) / 100.0f;
}

typedef void (*fdm_square_fn)(int16_t *x, int16_t *y);

/* rx, ry: the pad's raw left stick; px, py: the pad record's floats, the
 * game's read; fx, fy: the walk's x and y; square_left: 1 when the toolkit
 * squared the stick already, 0 when not, -1 unknown; square: the toolkit's
 * xbox_InputSquareStick, or NULL. Returns 1 and BLiNX 1's read in *x, *y,
 * or 0 when the walk's stick is not this pad's read (the walk's own values
 * then stand). Squaring only when square_left is 0, so a stick is never
 * stretched twice. */
static inline int fdm_walk_stick(int16_t rx, int16_t ry, float px, float py, float fx,
                                 float fy, int square_left, fdm_square_fn square, float *x,
                                 float *y)
{
    if (!(fabsf(fx - px) < FDM_MATCH) || !(fabsf(fy - py) < FDM_MATCH))
        return 0;
    if (square_left == 0 && square)
        square(&rx, &ry);
    *x = fdm_axis(rx, FDM_DZ_BLINX1);
    *y = fdm_axis(ry, FDM_DZ_BLINX1);
    return 1;
}

#endif
