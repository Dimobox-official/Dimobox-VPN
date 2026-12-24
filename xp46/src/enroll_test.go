package main

import (
	"encoding/json"
	"io"
	"net/http"
	"strings"
	"testing"
)

type mock struct {
	code int
	data string
}

func (m mock) RoundTrip(req *http.Request) (*http.Response, error) {
	if req.Method == "POST" {
		var v map[string]string
		if json.NewDecoder(req.Body).Decode(&v) != nil || v["key"] == "" || v["tunnel_type"] != "wireguard" || v["tos"] == "" || v["serial_number"] != "" || v["install_id"] != "" || v["email"] != "" {
			panic("bad request")
		}
	}
	return &http.Response{StatusCode: m.code, Header: http.Header{}, Body: io.NopCloser(strings.NewReader(m.data))}, nil
}
func TestResponses(t *testing.T) {
	good := `{"config":{"client_id":"AQID","interface":{"addresses":{"v4":"172.16.0.2","v6":"fd00::2"}},"peers":[{"public_key":"izIY/I188EQA3zDr0J2gwM79TbyXwoVIFOhs1omOa38=","endpoint":{"host":"example.invalid:2408"}}]}}`
	for _, c := range []struct {
		code   int
		body   string
		expect int
	}{
		{200, good, 0}, {403, "", 3}, {429, "", 4}, {200, "{}", 5}, {200, "oops", 5},
		{200, strings.ReplaceAll(good, "example.invalid:2408", "bad host:8080"), 5},
		{200, strings.ReplaceAll(good, "AQID", "AAAAAA=="), 5},
		{200, strings.ReplaceAll(good, "172.16.0.2", "oops"), 5},
	} {
		s, n := register(&http.Client{Transport: mock{c.code, c.body}})
		if n != c.expect || n != 0 && s != "" || n == 0 && (!strings.Contains(s, "Reserved = 1, 2, 3") || !strings.Contains(s, "example.invalid:2408")) {
			t.Errorf("status %d expected %d got %d", c.code, c.expect, n)
		}
	}
}
