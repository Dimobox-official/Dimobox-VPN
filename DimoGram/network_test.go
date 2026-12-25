package main

import (
	"bytes"
	"github.com/gotd/td/tg"
	"image"
	"image/jpeg"
	"strings"
	"testing"
)

func TestAttachment(t *testing.T) {
	for _, x := range []struct {
		ttl       int
		protected bool
		size      int64
		ok        bool
	}{{0, false, 10, true}, {1, false, 10, false}, {0, true, 10, false}, {0, false, 65 << 20, false}} {
		m := &tg.Message{Noforwards: x.protected, Media: &tg.MessageMediaDocument{Voice: true, TTLSeconds: x.ttl, Document: &tg.Document{Size: x.size}}}
		a := describe(m)
		if (a.loc != nil) != x.ok || !strings.Contains(a.label, "Голосовое") {
			t.Fatal(x)
		}
	}
}
func TestPhoto(t *testing.T) {
	p := &tg.MessageMediaPhoto{Photo: &tg.Photo{Sizes: []tg.PhotoSizeClass{&tg.PhotoSize{W: 32, Type: "s"}, &tg.PhotoSizeProgressive{W: 300, Type: "m"}}}}
	m := &tg.Message{Media: p}
	if describe(m).loc.(*tg.InputPhotoFileLocation).ThumbSize != "m" {
		t.Fatal("size")
	}
	p.TTLSeconds = 2
	if describe(m).loc != nil {
		t.Fatal("ttl")
	}
	p.TTLSeconds = 0
	m.Noforwards = true
	if describe(m).loc != nil {
		t.Fatal("protected")
	}
}
func TestPixels(t *testing.T) {
	var b bytes.Buffer
	jpeg.Encode(&b, image.NewRGBA(image.Rect(0, 0, 50, 50)), nil)
	if len(pixels(b.Bytes())) != 28*28*4 || pixels([]byte("bad")) != nil {
		t.Fatal("image")
	}
}
