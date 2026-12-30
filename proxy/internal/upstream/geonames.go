// Package upstream implements HTTP clients
// for fetching static map from GCP and cities coordinates from GeoNames
package upstream

import (
	"context"
	"encoding/json"
	"errors"
	"fmt"
	"net/http"
	"net/url"
	"strconv"

	"golang.org/x/sync/singleflight"
)

// MinCities and MaxCities limit the allowed city request count
const (
	geoNamesURL = "https://secure.geonames.org/searchJSON"
	MinCities   = 3
	MaxCities   = 400 // Matches `MAX_CITIES` in config_loader.cpp
)

// City represents a geographic location, (latitude, longitude) coordinates
type City struct {
	Lat float64 `json:"lat"`
	Lng float64 `json:"lng"`
}

// GeoNamesClient fetches and caches city coordinates from the GeoNames API
type GeoNamesClient struct {
	httpClient *http.Client
	username   string

	fetchGroup singleflight.Group
	cities     []City
}

// InitGeoNamesClient initializes a GeoNames client with an empty city cache, sharing the HTTP client
// so TCP connections are reused
func InitGeoNamesClient(httpClient *http.Client, username string) *GeoNamesClient {
	return &GeoNamesClient{httpClient: httpClient, username: username}
}

// LoadCities returns the requested number of cities cities
func (client *GeoNamesClient) LoadCities(ctx context.Context, count int) ([]City, error) {
	result, err, _ := client.fetchGroup.Do("cities", func() (any, error) {
		if client.cities == nil {
			// Other callers share this fetch, so the first one disconnecting must not cancel it
			cities, err := client.fetchCitiesFromGeoNames(context.WithoutCancel(ctx))
			if err != nil {
				return nil, err
			}

			client.cities = cities
		}

		return client.cities, nil
	})
	if err != nil {
		return nil, err
	}

	cities := result.([]City)

	return cities[:min(count, len(cities))], nil
}

// fetchCitiesFromGeoNames fetches `MaxCities` populated US places from the GeoNames API via HTTPS
func (client *GeoNamesClient) fetchCitiesFromGeoNames(ctx context.Context) ([]City, error) {
	query := url.Values{
		"country":      {"US"},
		"featureClass": {"P"},
		"maxRows":      {strconv.Itoa(MaxCities)},
		"username":     {client.username},
	}

	body, err := fetchResponseBody(ctx, client.httpClient, geoNamesURL+"?"+query.Encode())
	if err != nil {
		return nil, err
	}

	return geoNamesJSONToCities(body)
}

// geoNamesJSONToCities converts a GeoNames JSON response to cities. GeoNames sends coordinates as strings
// and can report errors with HTTP 200, so both are handled
func geoNamesJSONToCities(body []byte) ([]City, error) {
	var response struct {
		GeoNames []struct {
			Lat string `json:"lat"`
			Lng string `json:"lng"`
		} `json:"geonames"`
		Status *struct {
			Message string `json:"message"`
		} `json:"status"`
	}

	if err := json.Unmarshal(body, &response); err != nil {
		return nil, fmt.Errorf("failed to parse GeoNames response: %w", err)
	}

	if response.Status != nil {
		return nil, fmt.Errorf("GeoNames error: %s", response.Status.Message)
	}

	if len(response.GeoNames) == 0 {
		return nil, errors.New("GeoNames returned no cities")
	}

	cities := make([]City, 0, len(response.GeoNames))

	for _, place := range response.GeoNames {
		lat, latErr := strconv.ParseFloat(place.Lat, 64)
		lng, lngErr := strconv.ParseFloat(place.Lng, 64)
		if err := errors.Join(latErr, lngErr); err != nil {
			return nil, fmt.Errorf("failed to parse city coordinates: %w", err)
		}

		cities = append(cities, City{Lat: lat, Lng: lng})
	}

	return cities, nil
}
