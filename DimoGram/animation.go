package main

import (
	"compress/gzip"
	"context"
	"fmt"
	"github.com/gotd/td/tg"
	"io"
	"os"
	"path/filepath"
	"time"
	"unsafe"
)

func animate(ctx context.Context, p *playback) error {
	f, e := os.Open(p.file)
	if e != nil {
		return e
	}
	defer f.Close()
	r, e := gzip.NewReader(f)
	if e != nil {
		return e
	}
	defer r.Close()
	blob, e := io.ReadAll(io.LimitReader(r, 1048577))
	if e != nil || len(blob) > 1048576 {
		return fmt.Errorf("tgs")
	}
	exe, _ := os.Executable()
	ctx, cancel := context.WithTimeout(ctx, 10*time.Second)
	defer cancel()
	dir := filepath.Dir(p.file)
	if e = os.WriteFile(filepath.Join(dir, "input.json"), blob, 0600); e != nil {
		return e
	}
	if e = child(ctx, filepath.Join(filepath.Dir(exe), "DimoSticker.exe"), dir, "--render"); e != nil {
		return e
	}
	a, e := os.ReadFile(filepath.Join(dir, "frames.bin"))
	if e != nil || len(a) == 0 || len(a)%(160*160*4) != 0 {
		return fmt.Errorf("animation")
	}
	p.anim = a
	p.kind = "image"
	return nil
}
func paintMedia(d uintptr, p *playback) {
	w, hg := 352, 264
	b := p.frame
	if len(p.anim) > 0 {
		w, hg = 160, 160
		sz := w * hg * 4
		n := p.index * sz
		b = p.anim[n : n+sz]
		p.index = (p.index + 1) % (len(p.anim) / sz)
	}
	if len(b) < w*hg*4 {
		return
	}
	info := [10]uint32{40, uint32(w), uint32(-hg), 0x200001}
	dc := call("GetDC", d)
	bmp := gc("CreateDIBitmap", dc, uintptr(unsafe.Pointer(&info[0])), 4, uintptr(unsafe.Pointer(&b[0])), uintptr(unsafe.Pointer(&info[0])), 0)
	call("ReleaseDC", d, dc)
	if bmp != 0 {
		old := call("SendDlgItemMessageW", d, 202, 0x172, 0, bmp)
		if old != 0 {
			gc("DeleteObject", old)
		}
		p.bitmap = bmp
	}
}
func preview(ctx context.Context, a *tg.Client, d *tg.Document) (result, error) {
	dir, e := os.MkdirTemp("", "DimoGram-")
	if e != nil {
		return result{}, e
	}
	p := &playback{file: filepath.Join(dir, "preview.bin")}
	switch d.MimeType {
	case "application/x-tgsticker":
		p.kind = "tgs"
	case "video/webm":
		p.kind = "video"
	case "image/webp", "image/png", "image/jpeg":
		p.kind = "image"
	}
	if p.kind != "" && d.Size > 0 && d.Size <= 4<<20 {
		e = save(ctx, a, attachment{loc: &tg.InputDocumentFileLocation{ID: d.ID, AccessHash: d.AccessHash, FileReference: d.FileReference}}, p.file)
		if e == nil {
			e = prepare(ctx, p)
		}
		if e == nil {
			return result{play: p, dir: dir}, nil
		}
	}
	os.RemoveAll(dir)
	return result{}, fmt.Errorf("preview")
}
