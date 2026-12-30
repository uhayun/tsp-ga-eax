#pragma once

#include "city.hpp"

namespace tsp::cities {

// Fetches `num_cities` populated, US places from the proxy,
// and returns their coordinates
Cities load();

} // namespace tsp::cities
