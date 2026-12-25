package main

import (
	"github.com/gotd/td/tg"
	"strings"
	"testing"
)

func TestStickerChoice(t *testing.T) {
	ds := []tg.DocumentClass{&tg.Document{ID: 5, Attributes: []tg.DocumentAttributeClass{&tg.DocumentAttributeSticker{Alt: "😀"}}}, &tg.Document{ID: 7, Attributes: []tg.DocumentAttributeClass{&tg.DocumentAttributeCustomEmoji{Alt: "⭐"}}}}
	s, c := entries(ds, false), entries(ds, true)
	if len(s) != 1 || len(c) != 1 || s[0].doc.ID != 5 || c[0].doc.ID != 7 {
		t.Fatal("mixed catalog items")
	}
}
func TestMessageEmoji(t *testing.T) {
	v := makeRef(&tg.Message{ID: 11, Entities: []tg.MessageEntityClass{&tg.MessageEntityCustomEmoji{DocumentID: 512}}}, "Чат", "пример\nтекста")
	if v.id != 11 || len(v.emoji) != 1 || v.emoji[0] != 512 || strings.Contains(v.label, "\n") {
		t.Fatal(v)
	}
}
func TestPlaybackKinds(t *testing.T) {
	for typ, k := range map[string]string{"image/webp": "image", "video/webm": "video", "application/x-tgsticker": "tgs", "video/mp4": "video", "audio/ogg": "audio", "application/octet-stream": ""} {
		m := &tg.Message{Media: &tg.MessageMediaDocument{Document: &tg.Document{Size: 150, MimeType: typ}}}
		if describe(m).kind != k {
			t.Fatal(typ)
		}
		m.Noforwards = true
		if describe(m).loc != nil {
			t.Fatal("protected", typ)
		}
	}
}
