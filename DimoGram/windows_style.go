package main

import (
	"runtime"
	"strconv"
	"strings"
	"syscall"
	"unsafe"
)

const (
	classic = iota
	luna
	aero
	metro
	modern
	fluent
)

var desktop, buildNo int
var dpi = 96
var limitedDisplay bool
var normalFont, strongFont uintptr
var fontName = "Tahoma"
var designNames = []string{"Классика", "Luna", "Aero", "Metro", "Windows 10", "Windows 11"}

func styleFor(major, minor, build int) int {
	switch {
	case major >= 10 && build >= 22000:
		return fluent
	case major >= 10:
		return modern
	case major == 6 && minor >= 2:
		return metro
	case major == 6:
		return aero
	case major == 5 && minor >= 1:
		return luna
	}
	return classic
}
func initStyle() {
	v := [71]uint32{284}
	rtl := syscall.NewLazyDLL("ntdll.dll").NewProc("RtlGetVersion")
	if rtl.Find() == nil {
		rtl.Call(uintptr(unsafe.Pointer(&v[0])))
	}
	if v[1] == 0 {
		n, _, _ := syscall.NewLazyDLL("kernel32.dll").NewProc("GetVersion").Call()
		v[1] = uint32(n & 255)
		v[2] = uint32(n >> 8 & 255)
	}
	buildNo = int(v[3])
	desktop = styleFor(int(v[1]), int(v[2]), buildNo)
	if desktop >= aero {
		fontName = "Segoe UI"
		if f := u.NewProc("SetProcessDPIAware"); f.Find() == nil {
			f.Call()
		}
	}
	dc := call("GetDC", 0)
	dpi = int(gc("GetDeviceCaps", dc, 88))
	limitedDisplay = gc("GetDeviceCaps", dc, 12)*gc("GetDeviceCaps", dc, 14) <= 8
	call("ReleaseDC", 0, dc)
	if dpi < 96 || call("GetSystemMetrics", 0) <= 720 {
		dpi = 96
	}
	normalFont = face(14, 400)
	strongFont = face(15, 600)
	titleFont = face(23, 700)
}
func face(sz, weight int) uintptr {
	p := ptr(fontName)
	font := gc("CreateFontW", uintptr(sz*dpi/96), 0, 0, 0, uintptr(weight), 0, 0, 0, 1, 0, 0, 0, 0, uintptr(unsafe.Pointer(p)))
	runtime.KeepAlive(p)
	return font
}
func nativeFrame(d uintptr) {
	if d == 0 || desktop < modern {
		return
	}
	proc := syscall.NewLazyDLL("dwmapi.dll").NewProc("DwmSetWindowAttribute")
	if proc.Find() != nil {
		return
	}
	attr := func(i uintptr, x uint32) { proc.Call(d, i, uintptr(unsafe.Pointer(&x)), 4) }
	var dark uint32
	if ink[0] != 0 {
		dark = 1
	}
	if buildNo >= 18985 {
		attr(20, dark)
	} else if buildNo >= 17763 {
		attr(19, dark)
	}
	if desktop == fluent {
		attr(33, 2)
		attr(35, uint32(palette[1]))
		attr(36, uint32(ink[1]))
	}
}
func familyScheme(style int) scheme {
	switch style {
	case classic:
		return scheme{0xe8e8e8, 0x000080, 0xffffff}
	case luna:
		return scheme{0xe8effa, 0x1659bd, 0xffffff}
	case aero:
		return scheme{0xe5f2fb, 0x245e87, 0xffffff}
	case metro:
		return scheme{0xf2f2f2, 0x006aaf, 0xffffff}
	case fluent:
		return scheme{0xf1f5fa, 0x185b9a, 0xffffff}
	}
	return schemes[0]
}
func mapped(rgb uint32) uint32 {
	if !limitedDisplay {
		return rgb
	}
	if lightness(rgb) > 0.56 {
		return 0xffffff
	}
	if lightness(rgb) < 0.05 {
		return 0
	}
	r, g, b := rgb>>16, (rgb>>8)&255, rgb&255
	switch {
	case b > r && b > g:
		if r > g {
			return 0x800080
		}
		return 0x000080
	case r > g && r > b:
		return 0x800000
	case g > b && g > r:
		if b > r {
			return 0x008080
		}
		return 0x008000
	}
	return 0xc0c0c0
}
func uiFont(d uintptr, first, last int) {
	if desktop < aero {
		return
	}
	for i := first; i <= last; i++ {
		c := call("GetDlgItem", d, uintptr(i))
		if c != 0 {
			call("SendMessageW", c, 48, normalFont, 0)
		}
	}
}
func rounded(dc uintptr, r rect, c uintptr, curve int) {
	if curve == 0 || limitedDisplay {
		fill(dc, r, c)
		return
	}
	b := gc("CreateSolidBrush", c)
	op := gc("SelectObject", dc, gc("GetStockObject", 8))
	ob := gc("SelectObject", dc, b)
	gc("RoundRect", dc, uintptr(r.X), uintptr(r.Y), uintptr(r.R+1), uintptr(r.B+1), uintptr(curve), uintptr(curve))
	gc("SelectObject", dc, ob)
	gc("SelectObject", dc, op)
	gc("DeleteObject", b)
}
func buttonFace(dc uintptr, r rect, id int, bg, fg uintptr) {
	base := palette[0]
	if id == 121 {
		base = palette[1]
	}
	radius := []int{0, 7, 6, 0, 2, 12}[desktop]
	fill(dc, r, base)
	if limitedDisplay {
		rounded(dc, r, fg, 0)
		fill(dc, r.in(1), bg)
		return
	}
	if desktop == classic {
		fill(dc, r, 0x808080)
		fill(dc, r.in(2), bg)
		return
	}
	if desktop == luna || desktop == aero {
		rounded(dc, r, mix(bg, fg, 38), radius)
		rounded(dc, r.in(1), bg, radius)
		top := r.in(2)
		top.B /= 2
		rounded(dc, top, mix(bg, 0xffffff, 16), radius)
		return
	}
	rounded(dc, r, mix(bg, fg, 16), radius)
	rounded(dc, r.in(1), bg, radius)
}
func brand(d *drawInfo) {
	dc, r := d.DC, d.R
	fill(dc, r, palette[1])
	sz := min(r.B-10, int32(30*dpi/96))
	a := (r.B - sz) / 2
	box := rect{a, a, a + sz, a + sz}
	rounded(dc, box, ink[1], int(sz/2))
	paintText(dc, box, "D", strongFont, palette[1], false)
	r.X = box.R + 8
	paintText(dc, r, "DimoGram", strongFont, ink[1], true)
}
func chatRow(d *drawInfo) {
	dc, r := d.DC, d.R
	i := int(d.Index)
	bg, fg := palette[2], ink[2]
	if d.State&1 != 0 {
		bg, fg = palette[1], ink[1]
	}
	fill(dc, r, bg)
	if i < 0 || i >= len(indices) || indices[i] >= len(titles) {
		return
	}
	name := titles[indices[i]]
	letters := ""
	for _, v := range strings.Fields(name) {
		if v == "★" {
			continue
		}
		letters += strings.ToUpper(string([]rune(v)[0]))
		if len([]rune(letters)) >= 2 {
			break
		}
	}
	side := min(r.B-r.Y-8, int32(34*dpi/96))
	top := (r.Y + r.B - side) / 2
	ar := rect{6, top, 6 + side, top + side}
	c := mapped(schemes[indices[i]%8].Accent)
	rounded(dc, ar, uintptr(swap(c)), int(side))
	paintText(dc, ar, letters, normalFont, textInk(c), false)
	r.X = ar.R + 7
	r.R -= 5
	if indices[i] < len(snippets) && snippets[indices[i]] != "" {
		mid := (r.Y + r.B) / 2
		paintText(dc, rect{r.X, r.Y + 1, r.R, mid + 1}, name, strongFont, fg, true)
		secondary := mix(fg, bg, 24)
		if limitedDisplay {
			secondary = fg
		}
		paintText(dc, rect{r.X, mid - 1, r.R, r.B - 2}, snippets[indices[i]], normalFont, secondary, true)
	} else {
		paintText(dc, r, name, bodyFont, fg, true)
	}
}
func introduction(d *drawInfo) {
	dc, r := d.DC, d.R
	fill(dc, r, palette[2])
	lines := [][2]string{{"Настройте прокси", "Для TG WS запустите прокси в Dimobox."}, {"Войдите в Telegram", "Укажите свои API ID, API hash и номер телефона."}, {"Выберите чат", "Здесь появятся диалоги и поиск."}}
	row := r.B / 3
	for i, v := range lines {
		y := int32(i)*row + 5
		side := min(int32(24*dpi/96), row/3)
		b := rect{7, y, 7 + side, y + side}
		rounded(dc, b, palette[1], int(side))
		paintText(dc, b, strconv.Itoa(i+1), normalFont, ink[1], false)
		paintText(dc, rect{b.R + 6, y, r.R - 5, y + side}, v[0], strongFont, ink[2], true)
		gc("SelectObject", dc, normalFont)
		a := rect{10, y + side + 3, r.R - 8, y + row - 4}
		p := ptr(v[1])
		call("DrawTextW", dc, uintptr(unsafe.Pointer(p)), 0xffffffff, uintptr(unsafe.Pointer(&a)), 0x810)
		runtime.KeepAlive(p)
	}
}
