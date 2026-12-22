#pragma once
#include <utility>
#include <vector>

namespace decade
{
// A factory preset: parameter ids (without any suite prefix) and their values.
struct FactoryPreset { const char* name; std::vector<std::pair<const char*, float>> values; };
}
