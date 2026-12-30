package upstream

import (
	"context"
	"errors"
	"fmt"
	"io"
	"net/http"
	"net/url"
)

const maxUpstreamBytes = 8 << 20 // 8 MiB

// fetchResponseBody fetches a response body via an HTTPS GET request, with a size limit to protect memory.
// Errors never include the URL, because it holds secrets and errors get logged
func fetchResponseBody(ctx context.Context, client *http.Client, requestURL string) ([]byte, error) {
	request, err := http.NewRequestWithContext(ctx, http.MethodGet, requestURL, nil)
	if err != nil {
		return nil, errors.New("failed to build upstream request")
	}

	response, err := client.Do(request)
	if err != nil {
		var urlErr *url.Error
		if errors.As(err, &urlErr) {
			err = urlErr.Err
		}
		return nil, fmt.Errorf("upstream request failed: %w", err)
	}

	defer func() {
		_ = response.Body.Close()
	}()

	if response.StatusCode != http.StatusOK {
		return nil, fmt.Errorf("upstream returned status %d", response.StatusCode)
	}

	body, err := io.ReadAll(io.LimitReader(response.Body, maxUpstreamBytes+1))
	if err != nil {
		return nil, fmt.Errorf("failed to read upstream response: %w", err)
	}
	if int64(len(body)) > maxUpstreamBytes {
		return nil, fmt.Errorf("upstream response exceeded %d bytes", maxUpstreamBytes)
	}

	return body, nil
}
