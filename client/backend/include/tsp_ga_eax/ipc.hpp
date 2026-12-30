#pragma once

#include "tsp_ga_eax/city_loader.hpp"
#include "tsp_ga_eax/ga.hpp"
#include "tsp_ga_eax/tour.hpp"

#include <asio.hpp>

#include <optional>

namespace tsp::ipc {

// Local TCP server used for IPC with the LÖVE2D frontend:
// sends the cities array once, then a tour each generation for LÖVE2D to draw.
// Call: `init` -> `connect` -> `send_cities` -> `send_tour`
class IpcServer {
  public:
    // Sets up the TCP socket
    IpcServer();

    // Initializes the IPC server and starts listening for a TCP connection from LÖVE2D
    void init();

    // Waits for a TCP connection from LÖVE2D
    void connect();

    // Sends the cities array to LÖVE2D to draw once
    void send_cities(const Cities &cities);

    // Sends the chosen tour to LÖVE2D to draw each generation
    void send_tour(const Tour &tour);

  private:
    using tcp = asio::ip::tcp;

    static constexpr unsigned short FALLBACK_PORT_NUM = 56'767;

    asio::io_context io_;
    std::optional<tcp::acceptor> acceptor_;
    tcp::socket socket_;

    // Waits for an acknowledgement from LÖVE2D after sending data
    void wait_for_ack();
};

} // namespace tsp::ipc
