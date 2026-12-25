package main

import (
	"github.com/gotd/td/tg"
	"strings"
	"testing"
)

func TestProfileMedia(t *testing.T) {
	p := &tg.Photo{ID: 99, Sizes: []tg.PhotoSizeClass{&tg.PhotoSize{Type: "x", W: 500}}}
	if photoItem(p).kind != "image" {
		t.Fatal("image")
	}
	p.VideoSizes = []tg.VideoSizeClass{&tg.VideoSize{Type: "v", W: 240, Size: 50000}, &tg.VideoSize{Type: "w", W: 640, Size: 35 << 20}}
	x := photoItem(p)
	if x.kind != "video" || x.loc.(*tg.InputPhotoFileLocation).ThumbSize != "v" {
		t.Fatal("video")
	}
	var s strings.Builder
	people(&s, []int64{2}, []tg.UserClass{&tg.User{ID: 1, FirstName: "Other"}, &tg.User{ID: 2, Username: "visible", Bot: true}})
	if strings.Contains(s.String(), "Other") || !strings.Contains(s.String(), "visible") {
		t.Fatal("participants")
	}
}
