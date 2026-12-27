// Breaker Run - platform independent interface (implemented in game.cpp).
#pragma once
void gameSetSavePath(const char* path);
void gameGlInit(int w, int h);
void gameGlLost();
bool gameMaxRate();                                     // the player wants the highest refresh rate of the screen, not 60
void gameScreenRate(float highest, float current);      // refresh rates in Hz
void gameResize(int w, int h);
void gameTouch(int action, int id, float x, float y);   // 0 down, 1 move, 2 up
bool gameBack();                                        // true if handled
void gameFrame(float dt, float realDt = 0);   // dt: how far the world moves; realDt: true time since the last frame, for the speed measurements (0 = the same)
void gameAudioMix(short* out, int n);                   // 44.1 kHz mono, called from the audio thread
