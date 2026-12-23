// Breaker Run - native C++ port. Single translation unit: game.cpp + .inc modules.
#include "game.h"
#include <GLES2/gl2.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
#include <algorithm>
#include <mutex>

namespace {
#include "base.inc"
#include "iface.inc"      // contract between the workers (frozen)
#include "credits.inc"
#include "data.inc"
#include "font.inc"
#include "gfx.inc"
#include "audio.inc"
#include "sfx.inc"
#include "world.inc"
#include "chapters.inc"
#include "play.inc"
#include "ui.inc"
#include "chlook.inc"
#include "snddir.inc"
}
#include "api.inc"
