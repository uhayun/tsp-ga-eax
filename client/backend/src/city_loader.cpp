#include "tsp_ga_eax/city_loader.hpp"

#include "tsp_ga_eax/config_loader.hpp"

#include <curl/curl.h>
#include <nlohmann/json.hpp>

#include <cstddef>
#include <format>
#include <memory>
#include <stdexcept>
#include <string>

namespace tsp::cities {

namespace {

using Json = nlohmann::json;

constexpr long HTTP_OK = 200;

// libcurl callback to append HTTP received response buffers data to a string
std::size_t curl_write_cb(void *contents, std::size_t size, std::size_t count,
                          void *output_buffer) {
    static_cast<std::string *>(output_buffer)->append(static_cast<char *>(contents), size * count);
    return size * count;
}

} // namespace

Cities load() {
    const std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(curl_easy_init(),
                                                                   &curl_easy_cleanup);
    if (!curl) {
        throw std::runtime_error("Failed to initialize CURL\n");
    }

    std::string response;

    const std::string url =
        std::format("{}/v1/cities?count={}", get_config().proxy_url, get_config().num_cities);

    curl_easy_setopt(curl.get(), CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl.get(), CURLOPT_WRITEFUNCTION, curl_write_cb);
    curl_easy_setopt(curl.get(), CURLOPT_WRITEDATA, &response);

    // Follow HTTP redirects (301, 302) automatically
    curl_easy_setopt(curl.get(), CURLOPT_FOLLOWLOCATION, 1L);

    // Prevent the request from hanging indefinitely by limiting the connection and total timeouts
    curl_easy_setopt(curl.get(), CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(curl.get(), CURLOPT_TIMEOUT, 15L);

    CURLcode result = curl_easy_perform(curl.get());
    if (result != CURLE_OK) {
        throw std::runtime_error("Failed to perform CURL request\n");
    }

    long http_status = 0;
    curl_easy_getinfo(curl.get(), CURLINFO_RESPONSE_CODE, &http_status);
    if (http_status != HTTP_OK) {
        throw std::runtime_error(
            std::format("HTTP request failed with status code: {}\n", http_status));
    }

    if (response.empty()) {
        throw std::runtime_error("Received empty response\n");
    }

    Cities loaded_cities;

    try {
        const auto data = Json::parse(response);

        for (const auto &city : data.at("cities")) {
            loaded_cities.push_back({
                .lat = city.at("lat").get<double>(),
                .lng = city.at("lng").get<double>(),
            });
        }
    } catch (const Json::parse_error &e) {
        throw std::runtime_error(std::format("Failed to parse JSON response: {}\n", e.what()));
    } catch (Json::exception &e) {
        throw std::runtime_error(std::format("JSON exception occurred: {}\n", e.what()));
    }

    return loaded_cities;
}

} // namespace tsp::cities
