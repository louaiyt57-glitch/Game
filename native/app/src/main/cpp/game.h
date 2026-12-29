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
// Fights over a hotspot: what only the system can do. bindWifi ties a socket to the Wi-Fi network even when that has no internet, and names its interface; netMode: a match is open (keep Wi-Fi awake).
struct GamePlatform { bool (*bindWifi)(int fd, char* ifname, int cap) = nullptr; void (*netMode)(bool on) = nullptr; };
void gameSetPlatform(const GamePlatform& p);
bool gameKeepAwake();                                   // the screen must not switch off (waiting for friends in a match)
void gameQuit();                                        // the game is being closed: say goodbye to the other phones
void gameAudioMix(short* out, int n);                   // 44.1 kHz mono, called from the audio thread
