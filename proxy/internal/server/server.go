// Package server configures rate limiting and HTTP routing for the proxy
package server

import (
	"encoding/json"
	"fmt"
	"log"
	"net"
	"net/http"
	"strconv"
	"strings"
	"time"

	"github.com/go-chi/httprate"

	"github.com/uhayun/tsp-ga-eax/proxy/internal/upstream"
)

const (
	maxRequestBytes   = 64 << 10 // 64 KiB
	requestsPerMinute = 10
)

// handlers has upstream API clients used by the HTTP route handlers
type handlers struct {
	cityClient *upstream.GeoNamesClient
	mapClient  *upstream.StaticMapClient
}

// getClientIP returns the caller's IP for rate limiting.
// GCP's Cloud Run appends the real IP address to the end of the `X-Forwarded-For` HTTP header
func getClientIP(request *http.Request) (string, error) {
	if forwarded := strings.Join(request.Header.Values("X-Forwarded-For"), ","); forwarded != "" {
		entries := strings.Split(forwarded, ",")

		return strings.TrimSpace(entries[len(entries)-1]), nil
	}

	host, _, err := net.SplitHostPort(request.RemoteAddr)

	return host, err
}

// sendCities sends the cities as JSON over HTTP for `GET /v1/cities?count=N` after validating the count,
// so the client needs no GeoNames username
func (h handlers) sendCities(writer http.ResponseWriter, request *http.Request) {
	count, err := strconv.Atoi(request.URL.Query().Get("count"))
	if err != nil || count < upstream.MinCities || count > upstream.MaxCities {
		http.Error(writer, fmt.Sprintf("count must be %d-%d", upstream.MinCities, upstream.MaxCities), http.StatusBadRequest)
		return
	}

	cities, err := h.cityClient.LoadCities(request.Context(), count)
	if err != nil {
		log.Printf("Failed to load cities: %v", err)
		http.Error(writer, "failed to load cities", http.StatusBadGateway)
		return
	}

	writer.Header().Set("Content-Type", "application/json")

	if err := json.NewEncoder(writer).Encode(map[string][]upstream.City{"cities": cities}); err != nil {
		log.Printf("Failed to send cities: %v", err)
	}
}

// sendMapImg sends the map as PNG via HTTP for `POST /v1/map` after validating the size-limited JSON body,
// so the client cannot view/obtain the API key or signing secret
func (h handlers) sendMapImg(writer http.ResponseWriter, request *http.Request) {
	var params upstream.MapRequest

	decoder := json.NewDecoder(http.MaxBytesReader(writer, request.Body, maxRequestBytes))
	decoder.DisallowUnknownFields()

	if err := decoder.Decode(&params); err != nil {
		http.Error(writer, "invalid request body", http.StatusBadRequest)
		return
	}

	if err := params.ValidateMapRequest(); err != nil {
		http.Error(writer, err.Error(), http.StatusBadRequest)
		return
	}

	img, err := h.mapClient.FetchMapFromGCP(request.Context(), params)
	if err != nil {
		log.Printf("Failed to fetch map: %v", err)
		http.Error(writer, "failed to fetch map", http.StatusBadGateway)
		return
	}

	writer.Header().Set("Content-Type", "image/png")

	if _, err := writer.Write(img); err != nil {
		log.Printf("Failed to send map: %v", err)
	}
}

// BuildRateLimitedRouter builds router, which matches each HTTP path to its function behind a per-IP rate limit,
// so one user cannot spend whole quota
func BuildRateLimitedRouter(cityClient *upstream.GeoNamesClient, mapClient *upstream.StaticMapClient) http.Handler {
	h := handlers{cityClient: cityClient, mapClient: mapClient}

	router := http.NewServeMux()
	router.HandleFunc("GET /v1/cities", h.sendCities)
	router.HandleFunc("POST /v1/map", h.sendMapImg)

	limiter := httprate.Limit(requestsPerMinute, time.Minute, httprate.WithKeyFuncs(getClientIP))

	return limiter(router)
}
