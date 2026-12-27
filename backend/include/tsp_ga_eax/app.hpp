#pragma once

#include "tsp_ga_eax/ipc.hpp"

namespace tsp {

// Runs the application: connects to LÖVE2D, loads the cities, and runs the GA.
// `init` errors propagate to the caller, later ones are reported here
// because it's where both the GA and IPC are known
void run_app(ipc::IpcServer &server);

} // namespace tsp