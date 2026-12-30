// Runs a proxy between the TSP solving and visualizing client and the GeoNames, Google Static Maps API,
// so the API secrets stay on GCP's server and are hidden from users
package main

import (
	"errors"
	"log"
	"net/http"
	"time"

	"github.com/uhayun/tsp-ga-eax/proxy/internal/config"
	"github.com/uhayun/tsp-ga-eax/proxy/internal/server"
	"github.com/uhayun/tsp-ga-eax/proxy/internal/upstream"
)

const (
	upstreamTimeout   = 15 * time.Second
	readHeaderTimeout = 5 * time.Second
	readTimeout       = 10 * time.Second
	writeTimeout      = 30 * time.Second
)

func main() {
	cfg := config.Load()

	httpClient := &http.Client{Timeout: upstreamTimeout}

	mapClient, err := upstream.InitStaticMapClient(httpClient, cfg.StaticMapAPIKey, cfg.StaticMapSigningSecret)
	if err != nil {
		log.Fatal(err)
	}

	cityClient := upstream.InitGeoNamesClient(httpClient, cfg.GeoNamesUsername)

	httpServer := &http.Server{
		Addr:              ":" + cfg.Port,
		Handler:           server.BuildRateLimitedRouter(cityClient, mapClient),
		ReadHeaderTimeout: readHeaderTimeout,
		ReadTimeout:       readTimeout,
		WriteTimeout:      writeTimeout,
	}

	log.Printf("Listening on port %s", cfg.Port)

	if err := httpServer.ListenAndServe(); !errors.Is(err, http.ErrServerClosed) {
		log.Fatal(err)
	}
}
