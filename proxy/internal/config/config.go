// Package config loads then validates the proxy environment settings
package config

import (
	"log"
	"os"
)

const defaultPort = "8080"

// Config has runtime configuration for the HTTP requests handled by the proxy server
type Config struct {
	Port                   string
	GeoNamesUsername       string
	StaticMapAPIKey        string
	StaticMapSigningSecret string
}

// loadEnv reads a required environment variable (exits if it is empty), so secrets are never committed
// and a bad deploy fails at startup instead of on a user's first request
func loadEnv(name string) string {
	value := os.Getenv(name)
	if value == "" {
		log.Fatalf("%s environment variable is not set", name)
	}

	return value
}

// Load loads the proxy's configuration from environment variables
func Load() Config {
	port := os.Getenv("PORT") // Set by Cloud Run
	if port == "" {
		port = defaultPort
	}

	return Config{
		Port:                   port,
		GeoNamesUsername:       loadEnv("GEONAMES_USERNAME"),
		StaticMapAPIKey:        loadEnv("GOOGLE_MAPS_STATIC_API_KEY"),
		StaticMapSigningSecret: loadEnv("GOOGLE_MAPS_STATIC_API_SIGNING_SECRET"),
	}
}
