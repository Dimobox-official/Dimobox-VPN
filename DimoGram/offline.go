package main

import (
	"context"
	"fmt"
	"os"
	"path/filepath"
	"strings"
	"time"
)

func mediaCheck() int {
	exe, _ := os.Executable()
	dir := filepath.Dir(exe)
	temp, e := os.MkdirTemp("", "DimoCheck-")
	if e != nil {
		return 31
	}
	defer os.RemoveAll(temp)
	ctx, cancel := context.WithTimeout(context.Background(), 120*time.Second)
	defer cancel()
	for i, item := range []struct{ name, kind string }{{"test.tgs", "tgs"}, {"test.wav", "voice"}, {"test.avi", "round"}} {
		src := filepath.Join(dir, item.name)
		b, e := os.ReadFile(src)
		if e != nil {
			return 32 + i
		}
		dst := filepath.Join(temp, item.name)
		if os.WriteFile(dst, b, 0600) != nil {
			return 35 + i
		}
		if i == 0 {
			p := &playback{kind: "tgs", file: dst}
			if prepare(ctx, p) != nil || len(p.anim) < 160*160*4 {
				return 38
			}
			continue
		}
		f, _, e := recording(ctx, item.kind, "1|"+dst)
		if e != nil {
			return 40 + i
		}
		k := "audio"
		if i == 2 {
			k = "video"
		}
		p := &playback{kind: k, file: f}
		if prepare(ctx, p) != nil {
			return 50 + i
		}
		s, e := os.Stat(p.file)
		if e != nil || s.Size() < 1000 {
			return 60 + i
		}
	}
	return 0
}
func localView() {
	path := choose(false)
	if path == "" {
		return
	}
	typ := ""
	switch strings.ToLower(filepath.Ext(path)) {
	case ".mp4", ".avi", ".webm":
		typ = "video"
	case ".ogg", ".oga", ".mp3", ".wav", ".m4a":
		typ = "audio"
	case ".jpg", ".jpeg", ".png", ".webp":
		typ = "image"
	case ".tgs":
		typ = "tgs"
	default:
		notify("Выберите фото, WebP, TGS, MP4, AVI, WebM, OGG, WAV, MP3 или M4A.")
		return
	}
	s, e := os.Stat(path)
	if e != nil || !s.Mode().IsRegular() || s.Size() > 64<<20 {
		notify("Выберите обычный файл до 64 МБ.")
		return
	}
	locked(true)
	set(102, "   Подготовка медиа…")
	go func() {
		ctx, stop := context.WithTimeout(context.Background(), 120*time.Second)
		defer stop()
		dir, err := os.MkdirTemp("", "DimoView-")
		if err == nil {
			p := &playback{kind: typ, file: filepath.Join(dir, "preview"+filepath.Ext(path))}
			data, e := os.ReadFile(path)
			if e == nil && len(data) <= 64<<20 && os.WriteFile(p.file, data, 0600) == nil && prepare(ctx, p) == nil {
				post(result{kind: "player", play: p, dir: dir})
				return
			}
			os.RemoveAll(dir)
		}
		post(result{kind: "notice", text: fmt.Sprintf("Не удалось открыть %s. Проверьте формат и наличие DimoMedia и DimoSticker.", filepath.Base(path))})
	}()
}
