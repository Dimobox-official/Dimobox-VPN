package main

import (
	"runtime"
	"strings"
	"unicode/utf16"
	"unsafe"
)

var scrolled, scrollMax, grab int
var areas []rect
var textView bool

func refreshView() {
	active := stage == "ready" && selected >= 0 && !textView && len(messageRefs) > 0
	show(107, !active && stage == "ready")
	show(130, active)
	if active {
		call("InvalidateRect", item(130), 0, 0)
	}
}
func hit(x, y int) int {
	for i, r := range areas {
		if int(r.X) <= x && x < int(r.R) && int(r.Y) <= y && y < int(r.B) {
			return i
		}
	}
	return -1
}
func wrap(dc uintptr, r *rect, s string, measure bool) {
	p := ptr(s)
	flags := uintptr(0x10 | 0x800)
	if measure {
		flags |= 0x400
	}
	call("DrawTextW", dc, uintptr(unsafe.Pointer(p)), 0xffffffff, uintptr(unsafe.Pointer(r)), flags)
	runtime.KeepAlive(p)
}
func bubbles(d *drawInfo) {
	dc, r := d.DC, d.R
	fill(dc, r, palette[0])
	gap := int32(8 * dpi / 96)
	pad := gap + 3
	line := int32(20 * dpi / 96)
	gc("SetBkMode", dc, 1)
	areas = make([]rect, len(messageRefs))
	top := gap
	for i, v := range messageRefs {
		gc("SelectObject", dc, bodyFont)
		sz := rect{0, 0, r.R*4/5 - 2*pad, 0}
		wrap(dc, &sz, v.text, true)
		width := min(r.R*4/5, max(min(r.R*2/3, int32(205*dpi/96)), sz.R+2*pad))
		left := gap
		if v.out {
			left = r.R - gap - width - 5
		}
		areas[i] = rect{left, top, left + width, top + line + max(sz.B, line) + 2*pad}
		top = areas[i].B + gap
	}
	scrollMax = max(0, int(top-r.B))
	scrolled = min(scrollMax, max(0, scrolled))
	for i, v := range messageRefs {
		a := areas[i]
		a.Y -= int32(scrollMax - scrolled)
		a.B -= int32(scrollMax - scrolled)
		areas[i] = a
		if a.B <= 0 || a.Y > r.B {
			continue
		}
		bg, fg := palette[2], ink[2]
		if v.out {
			bg = palette[1]
			fg = ink[1]
		}
		radius := []int{0, 9, 10, 0, 6, 18}[desktop]
		rounded(dc, a, bg, radius)
		a = a.in(pad)
		sub := mix(fg, bg, 22)
		if limitedDisplay {
			sub = fg
		}
		tw := int32(76 * dpi / 96)
		paintText(dc, rect{a.X, a.Y, a.R - tw, a.Y + line}, v.name, strongFont, fg, true)
		paintText(dc, rect{a.R - tw, a.Y, a.R, a.Y + line}, v.date, normalFont, sub, false)
		gc("SelectObject", dc, bodyFont)
		gc("SetTextColor", dc, fg)
		a.Y += line
		wrap(dc, &a, v.text, false)
	}
	if scrollMax > 0 {
		size := max(16, int(r.B)*int(r.B)/(scrollMax+int(r.B)))
		y := int32((int(r.B) - size) * (scrollMax - scrolled) / scrollMax)
		fill(dc, rect{r.R - 4, y, r.R, y + int32(size)}, mix(palette[0], ink[0], 45))
	}
}
func moveView(by int) {
	scrolled = max(0, min(scrollMax, scrolled+by))
	call("InvalidateRect", item(130), 0, 0)
}
func chatInput(wnd, m, w, l uintptr) (uintptr, bool) {
	x, y := int(int16(l)), int(int16(l>>16))
	switch m {
	case 0x20a:
		moveView(int(int16(w>>16)) * dpi / 144)
		return 0, true
	case 0x100:
		switch w {
		case 38:
			moveView(32)
		case 40:
			moveView(-32)
		case 33:
			moveView(180)
		case 34:
			moveView(-180)
		case 36:
			moveView(scrollMax)
		case 35:
			moveView(-scrollMax)
		default:
			return 0, false
		}
		return 0, true
	case 0x201:
		call("SetFocus", wnd)
		drag.hwnd = wnd
		drag.x = x
		drag.y = y
		drag.active = true
		drag.ref = hit(x, y)
		if settings.Swipes && drag.ref >= 0 {
			call("SetTimer", wnd, 11, 580, 0)
		}
		grab = scrolled
		call("SetCapture", wnd)
		return 0, true
	case 0x200:
		if drag.active && drag.hwnd == wnd {
			if x-drag.x > 7 || drag.x-x > 7 || y-drag.y > 7 || drag.y-y > 7 {
				call("KillTimer", wnd, 11)
			}
			moveView(grab + y - drag.y - scrolled)
			return 0, true
		}
	case 0x215:
		call("KillTimer", wnd, 11)
		drag.active = false
	case 275:
		if w == 11 {
			call("KillTimer", wnd, 11)
			if drag.active && drag.hwnd == wnd && drag.ref >= 0 {
				drag.active = false
				call("ReleaseCapture")
				call("PostMessageW", h, 0x8005, 5, uintptr(drag.ref))
			}
			return 0, true
		}
	case 0x202:
		call("KillTimer", wnd, 11)
		if drag.active && drag.hwnd == wnd {
			drag.active = false
			call("ReleaseCapture")
			if settings.Swipes && drag.ref >= 0 {
				dir := detectSwipe(x-drag.x, y-drag.y)
				if dir != 0 {
					a := uintptr(1)
					if dir < 0 {
						a = 2
					}
					call("PostMessageW", h, 0x8005, a, uintptr(drag.ref))
				}
			}
		}
		return 0, true
	case 0x203, 0x205:
		idx := hit(x, y)
		if idx >= 0 {
			if m == 0x205 {
				call("PostMessageW", h, 0x8005, 5, uintptr(idx))
			} else if settings.Swipes {
				call("PostMessageW", h, 0x8005, 3, uintptr(idx))
			}
		}
		return 0, true
	}
	return 0, false
}
func showText(v messageRef) {
	textView = true
	refreshView()
	end := v.offset + len(utf16.Encode([]rune(strings.ReplaceAll(v.text, "\r\n", "\n"))))
	for i, x := range messageRefs {
		if x.id == v.id {
			if i+1 < len(messageRefs) {
				end = messageRefs[i+1].offset
			} else {
				end = int(call("GetWindowTextLengthW", item(107)))
			}
			break
		}
	}
	msg(107, 0xb1, uintptr(v.offset), uintptr(end))
	msg(107, 0xb7, 0, 0)
	call("SetFocus", item(107))
}
