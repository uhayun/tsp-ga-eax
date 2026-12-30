package upstream

import (
	"bytes"
	"context"
	"crypto/hmac"
	"crypto/sha1"
	"encoding/base64"
	"errors"
	"fmt"
	"net/http"
	"net/url"
	"strconv"
	"strings"
)

const (
	mapsOrigin = "https://maps.googleapis.com"
	mapsPath   = "/maps/api/staticmap"
	mapSize    = "640x640" // Must match `MAP_W` and `MAP_H` in map.lua
	mapScale   = "2"       // Must match `MAP_SCALE` in map.lua
	maxZoom    = 18
	maxURLLen  = 16384 // 16 KB
)

var pngSignature = []byte("\x89PNG\r\n\x1a\n")

// MapRequest has static map request parameters
type MapRequest struct {
	Center  City   `json:"center"`
	Zoom    int    `json:"zoom"`
	Markers []City `json:"markers"`
}

// StaticMapClient signs and fetches static map images
type StaticMapClient struct {
	httpClient *http.Client
	apiKey     string
	signingKey []byte
}

// InitStaticMapClient initializes a map client and decodes the URL-safe base64 signing secret once,
// so a bad secret fails at startup
func InitStaticMapClient(httpClient *http.Client, apiKey, secret string) (*StaticMapClient, error) {
	signingKey, err := base64.RawURLEncoding.DecodeString(strings.TrimRight(secret, "="))
	if err != nil {
		return nil, errors.New("signing secret is not valid URL-safe base64")
	}

	return &StaticMapClient{httpClient: httpClient, apiKey: apiKey, signingKey: signingKey}, nil
}

// isValidCoord returns whether a coordinate is a geographic location, so wrong coordinates don't get to GCP
func isValidCoord(coord City) bool {
	return coord.Lat >= -90 && coord.Lat <= 90 && coord.Lng >= -180 && coord.Lng <= 180
}

// ValidateMapRequest validates the zoom, marker count and coordinates against the allowed ranges,
// because the proxy is public and can't trust user input
func (params MapRequest) ValidateMapRequest() error {
	if params.Zoom < 0 || params.Zoom > maxZoom {
		return fmt.Errorf("zoom must be 0-%d", maxZoom)
	}

	if len(params.Markers) < MinCities || len(params.Markers) > MaxCities {
		return fmt.Errorf("markers count must be %d-%d", MinCities, MaxCities)
	}

	if !isValidCoord(params.Center) {
		return errors.New("center is out of range")
	}

	for _, marker := range params.Markers {
		if !isValidCoord(marker) {
			return errors.New("marker is out of range")
		}
	}

	return nil
}

// coordToString formats a coordinate as a string "lat,lng" with 5 decimals (~1m precision),
// in order to keep the map URL short, for the HTTP request's URL to GCP
func coordToString(coord City) string {
	return strconv.FormatFloat(coord.Lat, 'f', 5, 64) + "," +
		strconv.FormatFloat(coord.Lng, 'f', 5, 64)
}

// buildURLSignature signs the URL's path and query with HMAC-SHA1 and encodes it as URL-safe base64.
// Signing is defined as required in GCP
func (client *StaticMapClient) buildURLSignature(pathAndQuery string) string {
	hasher := hmac.New(sha1.New, client.signingKey)
	hasher.Write([]byte(pathAndQuery))

	return base64.URLEncoding.EncodeToString(hasher.Sum(nil))
}

// buildSignedMapURL builds the signed HTTPS URL for the Google Maps Static API,
// rejecting URLs over Google's length (memory size) limit
func (client *StaticMapClient) buildSignedMapURL(params MapRequest) (string, error) {
	var markers strings.Builder
	markers.WriteString("size:tiny") // Default `color:red`, save precious URL characters

	for _, marker := range params.Markers {
		markers.WriteByte('|')
		markers.WriteString(coordToString(marker))
	}

	query := url.Values{
		"center":  {coordToString(params.Center)},
		"zoom":    {strconv.Itoa(params.Zoom)},
		"size":    {mapSize},
		"scale":   {mapScale},
		"maptype": {"roadmap"},
		"markers": {markers.String()},
		"key":     {client.apiKey},
	}

	pathAndQuery := mapsPath + "?" + query.Encode()
	signedURL := mapsOrigin + pathAndQuery + "&signature=" + client.buildURLSignature(pathAndQuery)

	if len(signedURL) > maxURLLen {
		return "", errors.New("map URL is too long")
	}

	return signedURL, nil
}

// FetchMapFromGCP fetches the map image via HTTPS and checks the PNG signature,
// so the client never receives an error page as an image
func (client *StaticMapClient) FetchMapFromGCP(ctx context.Context, params MapRequest) ([]byte, error) {
	signedURL, err := client.buildSignedMapURL(params)
	if err != nil {
		return nil, err
	}

	img, err := fetchResponseBody(ctx, client.httpClient, signedURL)
	if err != nil {
		return nil, err
	}

	if !bytes.HasPrefix(img, pngSignature) {
		return nil, errors.New("upstream response is not a PNG")
	}

	return img, nil
}
