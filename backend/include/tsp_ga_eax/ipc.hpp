#pragma once

namespace tsp::ipc {

// Transfers the cities array once, and a tour each generation to Lua LÖVE2D in order to draw later
// using a standalone Asio TCP socket as an IPC local server connection
void run();

} // namespace tsp::ipc
