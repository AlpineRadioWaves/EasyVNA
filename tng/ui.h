/*
 * EasyVNA-TNG: the LCARS screens. GPL v3 or later.
 */
#pragma once
#include "gfx.h"
#include "core.h"

void ui_init(void);                 /* after the settings are loaded: shows the splash screen */
void ui_task(void);                 /* one round: input, one sweep point, drawing */
void ui_request_redraw(void);
