#pragma once

#include "city.hpp"

namespace tsp::cities {

// Fetches NUM_CITIES populated, US places from GeoNames API,
// and returns their coordinates
Cities load();

} // namespace tsp::cities
