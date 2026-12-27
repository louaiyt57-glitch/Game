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
#include <initializer_list>
#include <functional>
#include <map>
#include <memory>
#include <chrono>
#include <random>
#include <mutex>
#include <atomic>
#include <condition_variable>
#include <thread>

namespace {
#include "base.inc"
#include "bgwork.inc"
#include "data.inc"
#include "font.inc"
#include "gfx.inc"
#include "audio.inc"
#include "world.inc"
#include "play.inc"
#include "ui.inc"
}
#include "api.inc"
