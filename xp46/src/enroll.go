// Dimobox: one user-initiated WARP device registration, no background retries.
package main

import (
	"bytes"
	"crypto/ecdh"
	"crypto/rand"
	"crypto/tls"
	"crypto/x509"
	"encoding/base64"
	"encoding/json"
	"fmt"
	"io"
	"net"
	"net/http"
	"net/netip"
	"os"
	"regexp"
	"strconv"
	"strings"
	"time"
)

const endpoint = "https://api.cloudflareclient.com/v0a5641/reg"

var b64 = base64.StdEncoding

type peer struct {
	Key      string `json:"public_key"`
	Endpoint struct {
		Host, V4 string
		Ports    []int
	}
}
type device struct {
	ID, Token string
	Config    struct {
		Interface struct{ Addresses struct{ V4, V6 string } }
		Peers     []peer
		ClientID  string `json:"client_id"`
	}
}

func profile(d device, key string) (string, int) {
	c := d.Config
	if len(c.Peers) == 0 {
		return "", 5
	}
	p := c.Peers[0]
	pub, err := b64.DecodeString(p.Key)
	if err != nil || len(pub) != 32 || b64.EncodeToString(pub) != p.Key || bytes.Equal(pub, make([]byte, 32)) {
		return "", 5
	}
	host := p.Endpoint.Host
	if host == "" {
		host = p.Endpoint.V4
	}
	port := 2408
	if len(p.Endpoint.Ports) > 0 {
		port = p.Endpoint.Ports[0]
	}
	if h, s, e := net.SplitHostPort(host); e == nil {
		host = h
		port, _ = strconv.Atoi(s)
	}
	if port < 1 || port > 65535 || !regexp.MustCompile("^[a-zA-Z0-9.-]{1,253}$").MatchString(host) {
		return "", 5
	}
	v4, e := netip.ParseAddr(strings.TrimSuffix(c.Interface.Addresses.V4, "/32"))
	if e != nil || !v4.Is4() || v4.IsUnspecified() {
		return "", 5
	}
	addr := v4.String() + "/32"
	allowed := "0.0.0.0/0"
	if val := c.Interface.Addresses.V6; val != "" {
		v6, e := netip.ParseAddr(strings.TrimSuffix(val, "/128"))
		if e != nil || !v6.Is6() || v6.Zone() != "" {
			return "", 5
		}
		addr += ", " + v6.String() + "/128"
		allowed += ", ::/0"
	}
	reserved := ""
	if c.ClientID != "" {
		r, e := b64.DecodeString(c.ClientID)
		if e != nil || len(r) != 3 {
			return "", 5
		}
		reserved = fmt.Sprintf("Reserved = %d, %d, %d\n", r[0], r[1], r[2])
	}
	return fmt.Sprintf("[Interface]\nPrivateKey = %s\nAddress = %s\n[Peer]\nPublicKey = %s\nEndpoint = %s:%d\nAllowedIPs = %s\n%s", key, addr, p.Key, host, port, allowed, reserved), 0
}
func request(c *http.Client, method, url string, body []byte, token string) (device, int) {
	var d device
	req, err := http.NewRequest(method, url, bytes.NewReader(body))
	if err != nil {
		return d, 2
	}
	req.Header.Set("User-Agent", "Dimobox/4.1 (Windows)")
	req.Header.Set("Accept", "application/json")
	if body != nil {
		req.Header.Set("Content-Type", "application/json")
	}
	if token != "" {
		req.Header.Set("Authorization", "Bearer "+token)
	}
	resp, e := c.Do(req)
	if e != nil {
		return d, 2
	}
	defer resp.Body.Close()
	if resp.StatusCode == 429 {
		return d, 4
	}
	if resp.StatusCode < 200 || resp.StatusCode >= 300 {
		return d, 3
	}
	data, e := io.ReadAll(io.LimitReader(resp.Body, 262145))
	if e != nil || len(data) > 262144 || json.Unmarshal(data, &d) != nil {
		return d, 5
	}
	return d, 0
}
func register(c *http.Client) (string, int) {
	priv, e := ecdh.X25519().GenerateKey(rand.Reader)
	if e != nil {
		return "", 6
	}
	key := priv.Bytes()
	key[0] &= 248
	key[31] &= 127
	key[31] |= 64
	body, _ := json.Marshal(map[string]string{"key": b64.EncodeToString(priv.PublicKey().Bytes()), "key_type": "curve25519", "tunnel_type": "wireguard", "tos": time.Now().UTC().Format(time.RFC3339Nano), "model": "PC", "locale": "ru_RU", "fcm_token": "", "serial_number": "", "install_id": ""})
	d, n := request(c, "POST", endpoint, body, "")
	if n != 0 {
		return "", n
	}
	if len(d.Config.Peers) == 0 && d.Token != "" && regexp.MustCompile("^[A-Za-z0-9-]{1,100}$").MatchString(d.ID) {
		d, n = request(c, "GET", endpoint+"/"+d.ID, nil, d.Token)
		if n != 0 {
			return "", 5
		}
	}
	return profile(d, b64.EncodeToString(key))
}

type fixture struct{}

func (fixture) RoundTrip(req *http.Request) (*http.Response, error) {
	if req.URL.String() != endpoint || req.Method != "POST" {
		return nil, fmt.Errorf("offline")
	}
	return &http.Response{StatusCode: 200, Body: io.NopCloser(strings.NewReader(`{"config":{"client_id":"AQID","interface":{"addresses":{"v4":"172.16.0.2","v6":"fd00::2"}},"peers":[{"public_key":"izIY/I188EQA3zDr0J2gwM79TbyXwoVIFOhs1omOa38=","endpoint":{"host":"example.invalid:2408"}}]}}`)), Header: make(http.Header)}, nil
}
func run() int {
	if len(os.Args) != 2 || (os.Args[1] != "--register" && os.Args[1] != "--offline") {
		return 7
	}
	st, e := os.Stdout.Stat()
	if e != nil || st.Mode()&os.ModeNamedPipe == 0 {
		return 7
	}
	roots := x509.NewCertPool()
	pem, e := os.ReadFile("cacert.pem")
	if e != nil || !roots.AppendCertsFromPEM(pem) {
		return 6
	}
	c := &http.Client{Timeout: 14 * time.Second, CheckRedirect: func(*http.Request, []*http.Request) error { return http.ErrUseLastResponse }, Transport: &http.Transport{TLSClientConfig: &tls.Config{RootCAs: roots, MinVersion: tls.VersionTLS12}}}
	if os.Args[1] == "--offline" {
		c.Transport = fixture{}
	}
	conf, n := register(c)
	if n != 0 {
		return n
	}
	if _, e = io.WriteString(os.Stdout, conf); e != nil {
		return 7
	}
	return 0
}
func main() { os.Exit(run()) }
