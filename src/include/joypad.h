#pragma once

#include <Windows.h>
#include <mmsystem.h>

#include "EMCU.h"


void joypad_start();
void joypad_stop();

psx_pad_buttons_t joypad_get();