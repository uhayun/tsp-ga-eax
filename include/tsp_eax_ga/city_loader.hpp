#pragma once

#include "city.hpp"

namespace Tsp::Data {

// Fetches NUM_CITIES populated, US places from GeoNames API,
// and returns their coordinates
Cities load_cities();

} // namespace Tsp::Data
