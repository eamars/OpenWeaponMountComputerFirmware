/*
 * The timer's skins (ADR-036): each colour of its screens by its role, in Standard and in each girl's, as the boards
 * draw them (TIMER_SKINS in boards/timer_boards.py). No yellow or blue but a button's arc: her line is Claude's orange
 * and DeepSeek's mint. The buttons' arcs and the look-here tag are the same in every skin.
 */
#pragma once

#include <stdint.h>

typedef enum {
    TK_ROLE_GROUND,             /* behind everything */
    TK_ROLE_INK,                /* what is read first */
    TK_ROLE_CAPTION,
    TK_ROLE_TARGET,             /* a target's ground */
    TK_ROLE_PRESSED,            /* any target while a finger is on it */
    TK_ROLE_ACTION,             /* the screen's one main action, and its words */
    TK_ROLE_ACTION_INK,
    TK_ROLE_SWITCH_OFF,         /* a switch that is off; on, it is the action's */
    TK_ROLE_TRACK,              /* a bar's or a ring's empty part */
    TK_ROLE_MARK_BACK,          /* the scroll mark's */
    TK_ROLE_STRUCK,
    TK_ROLE_DANGER,             /* a target that cannot be undone or can do harm */
    TK_ROLE_ALERT,              /* time running out: her last petals */
    TK_ROLE_AXIS,               /* a plot's base line */
    TK_ROLE_LEVEL,              /* what the microphone hears now */
    TK_ROLE_LINE,               /* the level a shot must reach; her own colour */
    TK_ROLE_PETAL,              /* her wreath's, and its light */
    TK_ROLE_PETAL_IN,
    TK_ROLES,
} tk_role_t;

/* The role's colour, 0xRRGGBB, in the skin set */
uint32_t tk_colour(tk_role_t role);

/* The skin worn, from the next screen drawn */
void tk_skin_set(uint8_t skin);         /* tm_skin_t */
