package main

import (
	"strconv"
	"strings"
	"syscall"
	"unsafe"
)

var oldProc = map[uintptr]uintptr{}
var swipeCallback = syscall.NewCallback(swipeProc)
var pendingReply messageRef
var chatTitle string
var drag struct {
	hwnd      uintptr
	x, y, ref int
	active    bool
}

func linkGestures() {
	for _, i := range []int{102, 130, 103, 108} {
		handle := item(i)
		old := call("SetWindowLongW", handle, 0xfffffffc, swipeCallback)
		if old != 0 {
			oldProc[handle] = old
		}
	}
}
func startReply(r messageRef) {
	pendingReply = r
	set(102, "Ответ • "+r.label)
	set(109, "Ответить")
	call("SetFocus", item(108))
}
func clearReply() {
	pendingReply = messageRef{}
	set(109, "Отправить")
	set(102, chatTitle)
}
func detectSwipe(x, y int) int {
	if x < 0 {
		return -detectSwipe(-x, y)
	}
	if y < 0 {
		y = -y
	}
	if x < 66 || x < 3*y {
		return 0
	}
	return 1
}
func messageAt(n int) int {
	for i := len(messageRefs) - 1; i >= 0; i-- {
		if n >= messageRefs[i].offset {
			return i
		}
	}
	return -1
}
func swipeProc(wnd, m, w, l uintptr) uintptr {
	prev := oldProc[wnd]
	base := func() uintptr { return call("CallWindowProcW", prev, wnd, m, w, l) }
	if wnd == item(103) || wnd == item(108) {
		r := base()
		if (m == 15 || m == 0x318 || m == 0x317) && call("GetFocus") != wnd && call("GetWindowTextLengthW", wnd) == 0 {
			dc := w
			if m == 15 || dc == 0 {
				dc = call("GetDC", wnd)
				defer call("ReleaseDC", wnd, dc)
			}
			var box rect
			call("GetClientRect", wnd, uintptr(unsafe.Pointer(&box)))
			box.X = 7
			s := "Поиск чатов"
			if wnd == item(108) {
				s = "Написать сообщение…"
			}
			saved := gc("SaveDC", dc)
			paintText(dc, box, s, normalFont, mix(ink[2], palette[2], 35), true)
			gc("RestoreDC", dc, saved)
		}
		if m == 7 || m == 8 {
			call("InvalidateRect", wnd, 0, 1)
		}
		return r
	}
	if wnd == item(130) && !busy && !editing && stage == "ready" {
		if r, ok := chatInput(wnd, m, w, l); ok {
			return r
		}
	}
	if m == 0x215 && drag.hwnd == wnd {
		drag.active = false
	}
	if !settings.Swipes || stage != "ready" || busy || editing || wnd != item(102) {
		return base()
	}
	x, y := int(int16(l)), int(int16(l>>16))
	history := wnd == item(107)
	switch m {
	case 0x201:
		drag.active = false
		r := base()
		if busy || call("GetKeyState", 16)&0x8000 != 0 {
			return r
		}
		drag.hwnd = wnd
		drag.x = x
		drag.y = y
		drag.active = true
		if history {
			var begin uint32
			msg(107, 0xb0, uintptr(unsafe.Pointer(&begin)), 0)
			drag.ref = messageAt(int(begin))
		} else {
			call("SetCapture", wnd)
		}
		return r
	case 0x203:
		if history {
			idx := messageAt(int(msg(107, 0xd7, 0, l) & 65535))
			if idx >= 0 {
				drag.active = false
				call("PostMessageW", h, 0x8005, 3, uintptr(idx))
				return 0
			}
		}
	case 0x202:
		if drag.active && drag.hwnd == wnd {
			drag.active = false
			dir := detectSwipe(x-drag.x, y-drag.y)
			if !history {
				call("ReleaseCapture")
			}
			r := base()
			if dir != 0 {
				if history && drag.ref >= 0 {
					msg(107, 0xb1, 0xffffffff, 0)
					k := uintptr(1)
					if dir < 0 {
						k = 2
					}
					call("PostMessageW", h, 0x8005, k, uintptr(drag.ref))
				}
				if !history {
					call("PostMessageW", h, 0x8005, 4, uintptr(1-dir))
				}
			}
			return r
		}
	}
	return base()
}
func gesture(action, n int) {
	if busy || editing || stage != "ready" {
		return
	}
	if action == 4 {
		i := int(int32(msg(104, 0x188, 0, 0))) + n - 1
		if i >= 0 && i < len(indices) {
			if strings.TrimSpace(get(108)) != "" && !ask("Сменить чат и очистить черновик?") {
				return
			}
			msg(104, 0x186, uintptr(i), 0)
			call("SendMessageW", h, 273, 104|(1<<16), item(104))
		}
		return
	}
	if n < 0 || n >= len(messageRefs) {
		return
	}
	v := messageRefs[n]
	if action == 5 {
		messageActions(v)
		return
	}
	if action == 1 {
		startReply(v)
	} else {
		openReactions(v, action == 3)
	}
}
func sendText() {
	if pendingReply.id == 0 {
		request("send")
		return
	}
	queue("reply", strconv.Itoa(pendingReply.id)+"|"+get(108), selected)
}
