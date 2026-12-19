#pragma once

#include "tsp_ga_eax/city_loader.hpp"
#include "tsp_ga_eax/ga.hpp"
#include "tsp_ga_eax/tour.hpp"

#include <asio.hpp>

#include <optional>

namespace tsp::ipc {

class IpcServer {
  public:
    IpcServer();

    // Transfers the cities array once, and a tour each generation to Lua LÖVE2D in order to draw
    // later using a standalone Asio TCP socket as an IPC local server connection
    void run();

  private:
    using tcp = asio::ip::tcp;

    static constexpr unsigned short FALLBACK_PORT_NUM = 56767;

    asio::io_context io_;
    std::optional<tcp::acceptor> acceptor_;
    tcp::socket socket_;

    // Initializes the IPC server and starts listening for a TCP connection from LÖVE2D
    void init();

    // Waits for a TCP connection from LÖVE2D
    void connect();

    // Waits for an acknowledgement from LÖVE2D after sending data
    void wait_for_ack();

    // Sends the cities array to LÖVE2D to draw once
    void send_cities(const Cities &cities);

    // Sends the chosen tour to LÖVE2D to draw each generation
    void send_tour(const Tour &tour);
};

} // namespace tsp::ipc
