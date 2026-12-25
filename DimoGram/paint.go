package main

import (
	"fmt"
	"rsc.io/qr"
	"runtime"
	"syscall"
	"time"
	"unsafe"
)

type rect struct{ X, Y, R, B int32 }
type drawInfo struct {
	Kind, ID, Index, Action, State, Hwnd, DC uintptr
	R                                        rect
	Data                                     uintptr
}

func (r rect) in(a int32) rect { return rect{r.X + a, r.Y + a, r.R - a, r.B - a} }
func fill(dc uintptr, r rect, c uintptr) {
	brush := gc("CreateSolidBrush", c)
	call("FillRect", dc, uintptr(unsafe.Pointer(&r)), brush)
	gc("DeleteObject", brush)
}
func paintText(dc uintptr, r rect, s string, font, ink uintptr, left bool) {
	flags := uintptr(0x20 | 4 | 0x800 | 0x8000)
	if !left {
		flags |= 1
	}
	gc("SetTextColor", dc, ink)
	gc("SetBkMode", dc, 1)
	if font != 0 {
		gc("SelectObject", dc, font)
	}
	p := ptr(s)
	call("DrawTextW", dc, uintptr(unsafe.Pointer(p)), 0xffffffff, uintptr(unsafe.Pointer(&r)), flags)
	runtime.KeepAlive(p)
}
func mix(a, b uintptr, n int) uintptr {
	var v uintptr
	for s := 0; s < 24; s += 8 {
		v |= uintptr((int(a>>s&255)*(100-n)+int(b>>s&255)*n)/100) << s
	}
	return v
}
func swatch(d *drawInfo, n int, font uintptr) {
	r, dc := d.R, d.DC
	p := settings
	p.Theme = n
	v := resolved(p, time.Now().Hour())
	a := uintptr(swap(mapped(v.Accent)))
	bg, f := palette[2], ink[2]
	if n == settings.Theme {
		bg = palette[1]
		f = ink[1]
	}
	fill(dc, r, bg)
	w := min(int32(24), r.B-10)
	box := rect{5, 5, w + 5, w + 5}
	fill(dc, box, mix(bg, f, 40))
	fill(dc, box.in(1), uintptr(swap(mapped(v.Background))))
	fill(dc, rect{6, 6, w + 4, w/2 + 5}, a)
	r.X += w + 9
	r.R -= 2
	t := names[n]
	if n == settings.Theme {
		t = "• " + t
	}
	paintText(dc, r, t, font, f, true)
}
func previewTheme(d *drawInfo, font uintptr) {
	dc, r := d.DC, d.R
	w, hg := r.R, r.B
	fill(dc, r, palette[2])
	top := rect{0, 0, w, hg / 4}
	fill(dc, top, palette[1])
	paintText(dc, top.in(3), "DimoGram   /   "+names[settings.Theme], font, ink[1], false)
	bg := palette[0]
	fill(dc, rect{0, hg / 4, w, hg}, bg)
	box := rect{6, hg/4 + 5, w * 4 / 5, hg*5/8 - 2}
	fill(dc, box, palette[2])
	paintText(dc, box.in(4), "Привет! Как дела?", bodyFont, ink[2], true)
	box = rect{w / 4, hg*5/8 + 2, w - 6, hg - 5}
	fill(dc, box, palette[1])
	paintText(dc, box.in(4), "Всё отлично!", bodyFont, ink[1], true)
}
func drawItem(l uintptr) uintptr {
	if l == 0 {
		return 0
	}
	d := (*drawInfo)(unsafe.Pointer(l))
	dc, r, id := d.DC, d.R, int(d.ID)
	if d.Kind != 4 && id != 350 && id != 104 && id != 123 && id != 130 && id != 101 {
		return 0
	}
	s := gc("SaveDC", dc)
	defer gc("RestoreDC", dc, s)
	font := call("SendMessageW", d.Hwnd, 0x31, 0, 0)
	if font == 0 {
		font = gc("GetStockObject", 17)
	}
	switch {
	case id == 130:
		bubbles(d)
	case id == 101:
		brand(d)
	case id == 123:
		if loginQR != nil {
			paintLoginQR(d)
		} else {
			introduction(d)
		}
	case id == 104:
		chatRow(d)
	case id == 350:
		previewTheme(d, font)
	case id >= 310 && id <= 321:
		swatch(d, id-310, font)
	default:
		var b [96]uint16
		call("GetWindowTextW", d.Hwnd, uintptr(unsafe.Pointer(&b[0])), 96)
		t := syscall.UTF16ToString(b[:])
		bg, fg := palette[2], ink[2]
		if id == 109 || id == 118 || id == 1 {
			bg = palette[1]
			fg = ink[1]
		}
		if id == 121 {
			bg = mix(palette[1], ink[1], 15)
			fg = ink[1]
		}
		if id >= 330 && id <= 332 {
			v := []uint32{active.Background, active.Accent, active.Panel}[id-330]
			bg = uintptr(swap(v))
			fg = textInk(v)
			t = fmt.Sprintf("%s #%06X", t, v)
		}
		if d.State&4 != 0 {
			bg = mix(palette[0], ink[0], 9)
			fg = mix(bg, ink[0], 55)
		}
		if d.State&1 != 0 {
			bg = mix(bg, fg, 22)
		}
		if limitedDisplay {
			bg = uintptr(swap(mapped(swap(uint32(bg)))))
			fg = textInk(swap(uint32(bg)))
		}
		buttonFace(dc, r, id, bg, fg)
		paintText(dc, r.in(2), t, font, fg, false)
	}
	if d.State&16 != 0 {
		box := r.in(3)
		call("DrawFocusRect", dc, uintptr(unsafe.Pointer(&box)))
	}
	return 1
}

var loginQR *qr.Code
var qrExpiry time.Time

func paintLoginQR(d *drawInfo) {
	r := d.R
	fill(d.DC, r, 0xffffff)
	if time.Now().After(qrExpiry) {
		return
	}
	q := loginQR
	n := int32(q.Size)
	scale := min(r.R-r.X, r.B-r.Y) / (n + 8)
	x0 := r.X + (r.R-r.X-n*scale)/2
	y0 := r.Y + (r.B-r.Y-n*scale)/2
	for y := int32(0); y < n; y++ {
		for x := int32(0); x < n; x++ {
			if q.Black(int(x), int(y)) {
				a, b := x0+x*scale, y0+y*scale
				fill(d.DC, rect{a, b, a + scale, b + scale}, 0)
			}
		}
	}
}
