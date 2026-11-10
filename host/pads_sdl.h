// Non-XInput controllers through SDL3 (pads_sdl.cpp).
#pragma once
#include <cstdint>

struct PadState { uint32_t packet; uint16_t buttons; uint8_t lt, rt; int16_t lx, ly, rx, ry; };   // XInput layout and button bits

void sdl_pads_start();                                   // starts SDL's thread (once); BCR1_NOSDL leaves it off
int  sdl_pads_list(uint32_t* ids, int max);              // connected pads, by SDL joystick id
bool sdl_pad_read(uint32_t id, PadState& out);           // false once it is gone
void sdl_pad_rumble(uint32_t id, uint16_t lo, uint16_t hi);
