package main

import "testing"

func TestPublic(t *testing.T) {
	for _, s := range []string{"https://t.me@bad.example/user", "file:///tmp/one", "tg://login?token=sample", "https://t.me/login", "https://t.me/+invite", "https://t.me/nft/X-7/more"} {
		if a, b := parsePublic(s); a != "" || b != "" {
			t.Error(s)
		}
	}
	for _, s := range []string{"@example", "https://t.me/example", "tg://resolve?domain=example"} {
		if a, _ := parsePublic(s); a != "example" {
			t.Error(s)
		}
	}
	if _, g := parsePublic("https://t.me/nft/Example-123"); g != "Example-123" {
		t.Fatal(g)
	}
}
