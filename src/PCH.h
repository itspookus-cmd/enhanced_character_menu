#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define IMGUI_DEFINE_MATH_OPERATORS

#include "RE/Skyrim.h"
#include "REX/REX.h"
#include "SKSE/SKSE.h"

#include <SimpleIni.h>
#include <spdlog/sinks/basic_file_sink.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <mutex>
#include <string>
#include <string_view>

using namespace std::literals;

namespace logger = SKSE::log;

#define FUCK_API_ENABLE_SIMPLEINI
#include "API/FUCK_API.h"
#include "API/FUCK_Camera.h"
#include "Version.h"
