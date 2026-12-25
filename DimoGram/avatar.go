package main

import (
	"bytes"
	"context"
	"fmt"
	"github.com/gotd/td/telegram/downloader"
	"github.com/gotd/td/tg"
	"image/jpeg"
	"time"
	"unsafe"
)

type limited struct{ bytes.Buffer }

func (b *limited) Write(p []byte) (int, error) {
	if len(p)+b.Len() > 512*1024 {
		return 0, fmt.Errorf("image too large")
	}
	return b.Buffer.Write(p)
}
func avatar(ctx context.Context, a *tg.Client, c chat) []byte {
	if c.photo == 0 {
		return nil
	}
	ctx, cancel := context.WithTimeout(ctx, 4*time.Second)
	defer cancel()
	var b limited
	_, err := downloader.NewDownloader().Download(a, &tg.InputPeerPhotoFileLocation{Peer: c.peer, PhotoID: c.photo}).Stream(ctx, &b)
	if err != nil {
		return nil
	}
	return pixels(b.Bytes())
}
func pixels(b []byte) []byte {
	cfg, e := jpeg.DecodeConfig(bytes.NewReader(b))
	if e != nil || cfg.Width > 1200 || cfg.Height > 1200 || cfg.Width < 1 || cfg.Height < 1 {
		return nil
	}
	im, e := jpeg.Decode(bytes.NewReader(b))
	if e != nil {
		return nil
	}
	rgb := make([]byte, 28*28*4)
	for y := 0; y < 28; y++ {
		for x := 0; x < 28; x++ {
			r, g, b, _ := im.At(x*cfg.Width/28, y*cfg.Height/28).RGBA()
			i := (y*28 + x) * 4
			rgb[i] = byte(b >> 8)
			rgb[i+1] = byte(g >> 8)
			rgb[i+2] = byte(r >> 8)
		}
	}
	return rgb
}
func picture(rgb []byte) {
	var bmp uintptr
	if len(rgb) == 28*28*4 {
		info := [10]uint32{40, 28, 0xffffffe4, 0x200001}
		dc := call("GetDC", h)
		bmp = gc("CreateDIBitmap", dc, uintptr(unsafe.Pointer(&info[0])), 4, uintptr(unsafe.Pointer(&rgb[0])), uintptr(unsafe.Pointer(&info[0])), 0)
		call("ReleaseDC", h, dc)
	}
	old := msg(122, 0x172, 0, bmp)
	if old != 0 {
		gc("DeleteObject", old)
	}
	show(122, bmp != 0)
}
func statusName(u *tg.User) string {
	switch x := u.Status.(type) {
	case *tg.UserStatusOnline:
		if int64(x.Expires) > time.Now().Unix() {
			return "в сети"
		}
	case *tg.UserStatusOffline:
		return "был(а) " + time.Unix(int64(x.WasOnline), 0).Format("02.01 15:04")
	case *tg.UserStatusRecently:
		return "недавно"
	case *tg.UserStatusLastWeek:
		return "на этой неделе"
	case *tg.UserStatusLastMonth:
		return "в этом месяце"
	}
	return ""
}
