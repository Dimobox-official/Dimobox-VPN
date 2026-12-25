package main

import (
	"context"
	"errors"
	"fmt"
	_ "golang.org/x/image/webp"
	"image"
	"image/color"
	"image/draw"
	_ "image/png"
	"os"
	"path/filepath"
	"runtime"
	"strconv"
	"strings"
	"syscall"
	"time"
	"unsafe"
)

type playback struct {
	anim        []byte
	index       int
	file, kind  string
	frame       []byte
	cam, bitmap uintptr
	started     time.Time
	duration    int
	err         error
}

var current *playback
var dialogCallback = syscall.NewCallback(mediaProc)

func mci(s string) bool {
	p := ptr(s)
	v, _, _ := syscall.NewLazyDLL("winmm.dll").NewProc("mciSendStringW").Call(uintptr(unsafe.Pointer(p)), 0, 0, 0)
	runtime.KeepAlive(p)
	return v == 0
}
func transcode(ctx context.Context, in, out string, params ...string) error {
	exe, e := os.Executable()
	if e != nil {
		return e
	}
	return child(ctx, filepath.Join(filepath.Dir(exe), "DimoMedia.exe"), filepath.Dir(exe), append(append([]string{"-hide_banner", "-v", "error", "-nostdin", "-y", "-protocol_whitelist", "file", "-max_alloc", "67108864", "-threads", "1", "-i", in, "-threads", "1", "-fs", "256M"}, params...), out)...)
}
func frame(path string) ([]byte, error) {
	f, e := os.Open(path)
	if e != nil {
		return nil, e
	}
	defer f.Close()
	cfg, _, e := image.DecodeConfig(f)
	if e != nil || cfg.Width <= 0 || cfg.Height <= 0 || int64(cfg.Width)*int64(cfg.Height) > 16000000 {
		return nil, errors.New("image")
	}
	f.Seek(0, 0)
	im, _, e := image.Decode(f)
	if e != nil {
		return nil, e
	}
	const w, hg = 352, 264
	bg := image.NewRGBA(image.Rect(0, 0, w, hg))
	draw.Draw(bg, bg.Bounds(), image.NewUniform(color.RGBA{27, 41, 53, 255}), image.Point{}, draw.Src)
	sw, sh := cfg.Width, cfg.Height
	dw, dh := w, hg
	if sw*hg > sh*w {
		dh = max(1, sh*w/sw)
	} else {
		dw = max(1, sw*hg/sh)
	}
	for y := 0; y < dh; y++ {
		for x := 0; x < dw; x++ {
			sx, sy := x*sw/dw, y*sh/dh
			draw.Draw(bg, image.Rect((w-dw)/2+x, (hg-dh)/2+y, (w-dw)/2+x+1, (hg-dh)/2+y+1), im, image.Pt(sx, sy), draw.Over)
		}
	}
	for i := 0; i < len(bg.Pix); i += 4 {
		bg.Pix[i], bg.Pix[i+2] = bg.Pix[i+2], bg.Pix[i]
	}
	return bg.Pix, nil
}
func mediaDialog(p *playback) bool {
	current = p
	defer func() { current = nil }()
	mod, _, _ := syscall.NewLazyDLL("kernel32.dll").NewProc("GetModuleHandleW").Call(0)
	r := call("DialogBoxParamW", mod, 200, h, dialogCallback, 0)
	if p.bitmap != 0 {
		gc("DeleteObject", p.bitmap)
	}
	if p.err != nil || int32(r) == -1 {
		notify("Не удалось открыть устройство или воспроизвести файл. Проверьте драйверы и формат.")
		return false
	}
	return r == 1
}
func mediaProc(d, m, w, l uintptr) uintptr {
	p := current
	if p == nil {
		return 0
	}
	label := func(i uintptr, t string) {
		s := ptr(t)
		call("SetDlgItemTextW", d, i, uintptr(unsafe.Pointer(s)))
		runtime.KeepAlive(s)
	}
	rec := p.kind == "voice" || p.kind == "round"
	switch m {
	case 43:
		return drawItem(l)
	case 0x136, 0x138, 0x133, 0x134:
		return ctlColor(m, w, l)
	case 272:
		nativeFrame(d)
		uiFont(d, 201, 202)
		ok := true
		if rec {
			label(1, "Завершить запись")
			label(2, "Отменить")
			label(201, "Идёт запись…")
			if p.kind == "voice" {
				ok = mci("open new type waveaudio alias dgmic") && mci("set dgmic time format milliseconds") && mci("record dgmic to 60000")
			}
			if p.kind == "round" {
				ok = beginCamera(d, p)
			}
			p.started = time.Now()
			call("SetTimer", d, 1, 250, 0)
		} else if p.kind == "image" {
			paintMedia(d, p)
			if len(p.anim) > 0 {
				call("SetTimer", d, 1, 67, 0)
			}
			ok = p.bitmap != 0
			call("ShowWindow", call("GetDlgItem", d, 1), 0)
			label(201, "Изображение")
		} else {
			label(201, "Воспроизведение")
			label(1, "С начала")
			if p.kind == "audio" {
				ok = mci("open \"" + p.file + "\" type waveaudio alias dgplay")
			} else {
				parent := call("GetDlgItem", d, 202)
				ok = mci(fmt.Sprintf("open \"%s\" type avivideo alias dgplay style child parent %d", p.file, parent))
				if ok {
					mci("put dgplay destination at 0 0 352 264")
					mci("window dgplay state show")
				}
			}
			ok = ok && mci("play dgplay")
		}
		if !ok {
			p.err = errors.New("device")
			call("PostMessageW", d, 16, 0, 0)
		}
	case 275:
		if len(p.anim) > 0 {
			paintMedia(d, p)
			return 1
		}
		sec := int(time.Since(p.started) / time.Second)
		limit := 60
		if p.kind == "round" {
			limit = 30
		}
		label(201, fmt.Sprintf("Запись • %02d / %02d с", sec, limit))
		if sec >= limit {
			call("PostMessageW", d, 273, 1, 0)
		}
	case 16, 273:
		accept := m == 273 && w&65535 == 1
		if accept && !rec {
			mci("play dgplay from 0")
			return 1
		}
		call("KillTimer", d, 1)
		if p.cam != 0 {
			call("SendMessageW", p.cam, 1024+68, 0, 0)
			call("SendMessageW", p.cam, 1024+11, 0, 0)
			call("DestroyWindow", p.cam)
			p.cam = 0
		}
		if p.kind == "voice" {
			mci("stop dgmic")
			if accept && !mci("save dgmic \""+p.file+"\"") {
				p.err = errors.New("save")
			}
			mci("close dgmic")
		}
		if !rec {
			mci("close dgplay")
		}
		p.duration = max(1, int(time.Since(p.started).Seconds()+0.5))
		var v uintptr
		if accept {
			v = 1
		}
		call("EndDialog", d, v)
	default:
		return 0
	}
	return 1
}
func beginCamera(d uintptr, p *playback) bool {
	fn := syscall.NewLazyDLL("avicap32.dll").NewProc("capCreateCaptureWindowW")
	if fn.Find() != nil {
		return false
	}
	p.cam, _, _ = fn.Call(str("DimoGram"), 0x50000000, 0, 0, 352, 264, call("GetDlgItem", d, 202), 501)
	send := func(n, w, l uintptr) bool { return call("SendMessageW", p.cam, 1024+n, w, l) != 0 }
	if p.cam == 0 || !send(10, 0, 0) {
		return false
	}
	var opts [24]uint32
	if !send(65, 96, uintptr(unsafe.Pointer(&opts[0]))) {
		return false
	}
	opts[0], opts[1], opts[3], opts[8], opts[13], opts[14] = 66667, 0, 1, 1, 1, 30
	opts[10], opts[11], opts[12] = 0, 0, 0
	if !send(64, 96, uintptr(unsafe.Pointer(&opts[0]))) {
		return false
	}
	s := ptr(p.file)
	ok := send(120, 0, uintptr(unsafe.Pointer(s)))
	runtime.KeepAlive(s)
	send(53, 1, 0)
	send(50, 1, 0)
	return ok && send(62, 0, 0)
}
func record(k string) {
	device := "микрофон"
	ext := ".wav"
	if k == "round" {
		device = "камеру и микрофон"
		ext = ".avi"
	}
	if !ask("Включить " + device + " для записи? Перед отправкой потребуется подтверждение.") {
		return
	}
	dir, e := os.MkdirTemp("", "DimoGram-")
	if e != nil {
		return
	}
	p := &playback{kind: k, file: filepath.Join(dir, "record"+ext)}
	if !mediaDialog(p) || !ask("Отправить запись ("+strconv.Itoa(p.duration)+" с) в чат «"+titles[selected]+"»?") {
		os.RemoveAll(dir)
		return
	}
	queue(k, fmt.Sprintf("%d|%s", p.duration, p.file), selected)
}
func prepare(ctx context.Context, p *playback) error {
	src := p.file
	switch p.kind {
	case "tgs":
		return animate(ctx, p)
	case "image":
		b, e := frame(src)
		p.frame = b
		return e
	case "audio":
		p.file = src + ".wav"
		return transcode(ctx, src, p.file, "-vn", "-t", "600", "-ac", "1", "-ar", "44100", "-c:a", "pcm_s16le")
	case "video":
		p.file = src + ".avi"
		return transcode(ctx, src, p.file, "-t", "180", "-vf", "fps=15,scale=352:264:force_original_aspect_ratio=decrease,pad=352:264:(ow-iw)/2:(oh-ih)/2", "-c:v", "msvideo1", "-pix_fmt", "rgb555le", "-c:a", "pcm_s16le", "-ac", "1", "-ar", "44100")
	}
	return errors.New("format")
}
func recording(ctx context.Context, k, t string) (string, int, error) {
	s, path, _ := strings.Cut(t, "|")
	sec, _ := strconv.Atoi(s)
	if k == "voice" {
		return path + ".ogg", sec, transcode(ctx, path, path+".ogg", "-strict", "experimental", "-c:a", "opus", "-ar", "48000", "-ac", "1", "-b:a", "32k")
	}
	return path + ".mp4", sec, transcode(ctx, path, path+".mp4", "-t", "30", "-vf", "crop=min(iw\\,ih):min(iw\\,ih),scale=240:240,fps=15", "-c:v", "mpeg4", "-q:v", "5", "-pix_fmt", "yuv420p", "-c:a", "aac", "-ac", "1", "-movflags", "+faststart")
}
