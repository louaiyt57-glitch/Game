// Breaker Run - platform independent interface (implemented in game.cpp).
#pragma once
void gameSetSavePath(const char* path);
void gameGlInit(int w, int h);
void gameGlLost();
void gameResize(int w, int h);
void gameTouch(int action, int id, float x, float y);   // 0 down, 1 move, 2 up
bool gameBack();                                        // true if handled
void gameFrame(float dt);
void gameAudioMix(short* out, int n);                   // 44.1 kHz mono, called from the audio thread
