package main

import (
	"context"
	"encoding/hex"
	"fmt"
	"os"
	"path/filepath"
	"runtime"
	"strconv"
	"strings"
	"syscall"
	"time"
	"unsafe"
)

var u = syscall.NewLazyDLL("user32.dll")
var g = syscall.NewLazyDLL("gdi32.dll")

func call(n string, a ...uintptr) uintptr { v, _, _ := u.NewProc(n).Call(a...); return v }
func gc(n string, a ...uintptr) uintptr   { v, _, _ := g.NewProc(n).Call(a...); return v }
func ptr(s string) *uint16 {
	v, _ := syscall.UTF16PtrFromString(strings.ReplaceAll(s, "\x00", ""))
	return v
}
func str(s string) uintptr { return uintptr(unsafe.Pointer(ptr(s))) }

var h uintptr

func item(i int) uintptr { return call("GetDlgItem", h, uintptr(i)) }
func show(i int, on bool) {
	v := uintptr(0)
	if on {
		v = 5
	}
	call("ShowWindow", item(i), v)
}
func enable(i int, on bool) {
	v := uintptr(0)
	if on {
		v = 1
	}
	call("EnableWindow", item(i), v)
}
func set(i int, s string) {
	p := ptr(s)
	call("SetWindowTextW", item(i), uintptr(unsafe.Pointer(p)))
	runtime.KeepAlive(p)
}
func get(i int) string {
	b := make([]uint16, 8192)
	n := call("GetWindowTextW", item(i), uintptr(unsafe.Pointer(&b[0])), uintptr(len(b)))
	return syscall.UTF16ToString(b[:n])
}
func msg(i int, m, w, l uintptr) uintptr { return call("SendMessageW", item(i), m, w, l) }
func ask(s string) bool {
	p := ptr(s)
	r := call("MessageBoxW", h, uintptr(unsafe.Pointer(p)), str("DimoGram"), 0x124)
	runtime.KeepAlive(p)
	return r == 6
}

var events = make(chan result, 8)

func post(r result) { events <- r; call("PostMessageW", h, 0x8001, 0, 0) }

var stage, server string
var channelOpen bool
var titles, snippets []string
var indices []int
var selected = -1
var busy bool
var cancel context.CancelFunc
var done chan struct{}
var brushes [3]uintptr
var titleFont, bodyFont uintptr
var pending int

func locked(v bool) {
	busy = v
	for _, i := range []int{103, 104, 105, 106, 109, 118} {
		enable(i, !v)
	}
	enable(109, !v && selected >= 0)
	for i := 125; i <= 129; i++ {
		enable(i, !v && selected >= 0)
	}
	if stage != "ready" {
		enable(105, false)
	}
}
func list() {
	msg(104, 0x184, 0, 0)
	indices = nil
	for i, name := range titles {
		if !strings.Contains(strings.ToLower(name), strings.ToLower(get(103))) {
			continue
		}
		p := ptr("  " + name)
		indices = append(indices, i)
		msg(104, 0x180, 0, uintptr(unsafe.Pointer(p)))
		runtime.KeepAlive(p)
		if selected == i {
			msg(104, 0x186, uintptr(len(indices)-1), 0)
		}
	}
}
func status() {
	t := "Прокси"
	if server != "" {
		t = "Прокси • вкл"
	}
	set(106, t)
}
func handle(r result) {
	if r.kind == "qr" {
		if stage == "qr" {
			loginQR = r.qr
			qrExpiry = r.expires
			call("InvalidateRect", item(123), 0, 1)
			set(120, "    Вход по QR-коду")
			set(119, "Настройки → Устройства → Подключить устройство. Сканируйте код слева. Он обновляется автоматически.")
		}
		return
	}
	if loginQR != nil {
		loginQR = nil
		call("InvalidateRect", item(123), 0, 1)
	}
	show(131, r.kind == "fail")
	enable(131, true)
	locked(false)
	if r.kind == "list" || r.kind == "error" {
		for i := 125; i <= 129; i++ {
			show(i, true)
		}
		enable(105, true)
		show(123, false)
		show(104, true)
	}
	switch r.kind {
	case "reactions", "quickReaction":
		set(102, chatTitle)
		reactionMenu(r.reactions, r.kind == "quickReaction")
	case "confirmReaction":
		if r.play != nil {
			mediaDialog(r.play)
			os.RemoveAll(r.dir)
		}
		t := "Поставить выбранную реакцию?"
		if r.reactions.has(r.text) {
			t = "Убрать выбранную реакцию?"
		}
		if ask(t) {
			queue("react", strconv.Itoa(r.reactions.msg)+"|"+r.text, r.reactions.chat)
		} else {
			set(102, chatTitle)
		}
	case "packs", "emojiPacks", "packsReaction":
		set(102, "   Наборы")
		if len(r.titles) == 0 {
			notify("Нет установленных наборов.")
		} else if n := popup(r.titles); n >= 0 {
			queue("pack", r.kind, n)
		}
	case "confirm":
		set(102, "   DimoGram")
		confirmItem(r)
	case "album":
		set(102, chatTitle)
		if len(r.titles) == 0 {
			notify("Нет доступных аватарок.")
		} else if i := popup(r.titles); i >= 0 {
			queue("photoPlay", "", i)
		}
	case "player":
		mediaDialog(r.play)
		os.RemoveAll(r.dir)
		if selected >= 0 {
			set(102, titles[selected])
		} else {
			set(102, "Неофициальный клиент Telegram")
		}
	case "notice":
		notify(r.text)
		set(102, "   DimoGram")
	case "stickers", "fav", "custom", "status", "reactionPicks":
		set(102, "   DimoGram")
		catalogUI(r)
	case "fail", "code", "password":
		if r.kind == "fail" {
			set(115, "")
			set(117, "")
			enable(105, false)
		}
		for i := 116; i <= 118; i++ {
			show(i, true)
		}
		set(120, "    Начало работы")
		set(111, "Войдите в существующий аккаунт Telegram")
		stage = r.kind
		if stage == "fail" {
			stage = ""
			for i := 112; i <= 115; i++ {
				show(i, true)
			}
			set(116, "Телефон")
			set(118, "Получить код")
			msg(117, 0xcc, 0, 0)
		} else {
			for i := 112; i <= 115; i++ {
				show(i, false)
			}
			set(115, "")
			set(117, "")
			set(118, "Войти")
			set(116, "Код")
			if stage == "password" {
				set(116, "Пароль")
				msg(117, 0xcc, 42, 0)
			}
			call("SetFocus", item(117))
		}
		set(119, r.text)
	case "error":
		if stage != "ready" {
			set(117, "")
			set(115, "")
			stage = "ready"
			for i := 110; i <= 120; i++ {
				show(i, false)
			}
			show(103, true)
			show(107, true)
			show(108, true)
			show(109, true)
		}
		set(102, "   "+r.text)
	case "list":
		picture(nil)
		available = nil
		stage = "ready"
		titles = r.titles
		snippets = r.snippets
		selected = -1
		clearReply()
		messageRefs = nil
		scrolled = 0
		refreshView()
		locked(false)
		set(117, "")
		set(115, "")
		for i := 110; i <= 120; i++ {
			show(i, false)
		}
		for _, i := range []int{103, 107, 108, 109} {
			show(i, true)
		}
		set(102, "   Выберите чат • "+strconv.Itoa(len(titles)))
		set(107, "")
		set(108, "")
		enable(108, false)
		enable(109, false)
		list()
		if r.number > 0 && r.number <= len(titles) {
			set(103, "")
			selected = r.number - 1
			list()
			request("read")
		}
	case "saved":
		set(102, "   Файл сохранён")
	case "read", "send", "file", "voice", "round", "emojiSend", "stickerSend", "reply", "react":
		channelOpen = r.channel
		messageRefs = r.messages
		if len(r.messages) > 0 && selected >= 0 && selected < len(snippets) {
			z := r.messages[len(r.messages)-1]
			s := strings.Join(strings.Fields(z.text), " ")
			if z.out {
				s = "Вы: " + s
			}
			if snippets[selected] != s {
				snippets[selected] = s
				call("InvalidateRect", item(104), 0, 0)
			}
		}
		refreshView()
		available = r.files
		if r.kind != "read" || call("GetWindowTextLengthW", item(107)) == 0 || !textView {
			set(107, r.text)
			msg(107, 0xb1, 0xffffffff, 0xffffffff)
			msg(107, 0x115, 7, 0)
		} else {
			first := msg(107, 0xce, 0, 0)
			set(107, r.text)
			msg(107, 0xb6, 0, first)
		}
		if len(r.image) > 0 {
			picture(r.image)
		}
		title := titles[selected]
		if r.sub != "" {
			title += " • " + r.sub
		}
		chatTitle = title
		set(102, title)
		if r.kind == "reply" {
			clearReply()
		} else if pendingReply.id != 0 {
			set(102, "Ответ • "+pendingReply.label)
		}
		enable(108, true)
		if r.kind == "send" || r.kind == "reply" {
			set(108, "")
			call("SetFocus", item(108))
		}
	}
	if pending != 0 {
		n := pending
		pending = 0
		call("PostMessageW", h, 0x8002, uintptr(n), 0)
	}
}
func request(k string) {
	if busy || stage != "ready" {
		return
	}
	locked(true)
	commands <- command{k, get(108), selected}
}
func authStart(byQR bool) {
	if busy || stage == "ready" || stage == "qr" {
		return
	}
	if stage == "" {
		id, e := strconv.Atoi(get(113))
		hash := strings.TrimSpace(get(115))
		phone := strings.TrimSpace(get(117))
		b, err := hex.DecodeString(hash)
		if e != nil || id <= 0 || err != nil || len(b) != 16 || !byQR && (len(phone) < 7 || !strings.HasPrefix(phone, "+")) {
			set(119, "Проверьте API ID, API hash и номер с кодом страны (+…).")
			return
		}
		if byQR {
			phone = ""
			stage = "qr"
			set(131, "Отменить вход")
			set(115, "")
			for i := 112; i <= 118; i++ {
				show(i, false)
			}
			set(111, "Откройте Telegram на телефоне")
		}
		ctx, c := context.WithCancel(context.Background())
		cancel = c
		done = make(chan struct{})
		go func(addr string, finished chan struct{}) {
			defer close(finished)
			connect(ctx, id, hash, phone, addr)
			if ctx.Err() != nil && byQR {
				post(result{kind: "fail", text: "Вход отменён."})
			}
		}(server, done)
	} else {
		if get(117) == "" {
			return
		}
		commands <- command{text: get(117)}
		set(117, "")
	}
	enable(131, byQR)
	locked(true)
	set(119, "Подключение к Telegram…")
}
func offer(n int) {
	if n != 1443 && n != 1444 {
		return
	}
	if busy {
		pending = n
		return
	}
	dest := "127.0.0.1:" + strconv.Itoa(n)
	if stage != "" {
		set(102, "   Для смены прокси нужен новый вход")
		if !ask("Перезапустить DimoGram для подключения SOCKS5 " + dest + "? Понадобится новый вход.") {
			return
		}
		restart = n
		call("PostMessageW", h, 16, 0, 0)
		return
	}
	if ask("Подключить прокси Dimobox?\n\nSOCKS5    " + dest + "\n\nДо закрытия DimoGram весь трафик Telegram пойдёт через этот адрес.") {
		server = dest
		status()
		set(119, "SOCKS5 "+dest+" • подключение при входе")
	}
}

var restart int

func proc(hwnd, m, w, l uintptr) uintptr {
	switch m {
	case 272:
		h = hwnd
		settings = readPrefs(settingsPath)
		fit()
		uiFont(h, 101, 131)
		msg(104, 0x1a0, 0, uintptr(50*dpi/96))
		linkGestures()
		for i := 125; i <= 129; i++ {
			show(i, false)
		}
		colors()
		show(130, false)
		show(104, false)
		show(122, false)

		msg(110, 0x30, titleFont, 0)
		msg(107, 0xc5, 500000, 0)
		msg(108, 0xc5, 4096, 0)
		for _, i := range []int{103, 107, 108, 109} {
			show(i, false)
		}
		enable(105, false)
		call("SetFocus", item(113))
		call("SetTimer", h, 1, 15000, 0)
		if len(os.Args) == 2 {
			switch os.Args[1] {
			case "--test":
				call("PostMessageW", h, 16, 0, 0)
			case "--socks=1443", "--socks=1444":
				n, _ := strconv.Atoi(os.Args[1][8:])
				call("PostMessageW", h, 0x8002, uintptr(n), 0)
			}
		}
		return 0
	case 0x136, 0x138, 0x133, 0x134:
		return ctlColor(m, w, l)
	case 44:
		if w == 104 && l != 0 {
			(*[5]uint32)(unsafe.Pointer(l))[4] = uint32(42 * dpi / 96)
			return 1
		}
		return 0
	case 43:
		return drawItem(l)
	case 0x1a, 0x15, 0x1e:
		if h != 0 && !editing {
			colors()
		}
	case 0x20a:
		if stage == "ready" && selected >= 0 && !textView {
			moveView(int(int16(w>>16)) * dpi / 144)
			return 1
		}
		return 0
	case 0x8005:
		gesture(int(w), int(l))
	case 0x8001:
		select {
		case r := <-events:
			handle(r)
		default:
		}
	case 0x8002:
		call("ShowWindow", h, 9)
		call("SetForegroundWindow", h)
		offer(int(w))
	case 275:
		if loginQR != nil && time.Now().After(qrExpiry) {
			call("InvalidateRect", item(123), 0, 1)
		}
		if !editing && settings.Theme >= 9 && resolved(settings, time.Now().Hour()) != active {
			colors()
		}
		if stage == "ready" && selected >= 0 && !busy && !drag.active && msg(107, 0xb0, 0, 0)&65535 == msg(107, 0xb0, 0, 0)>>16 && call("IsWindowEnabled", h) != 0 {
			request("read")
		}
	case 273:
		id := int(w & 65535)
		switch id {
		case 125, 126, 127, 128, 129:
			if !busy && selected >= 0 {
				mediaAction([]int{5, 6, 9, 7, 8}[id-125])
			}
		case 121:
			if !busy {
				more()
			}
		case 2:
			if pendingReply.id != 0 {
				clearReply()
				return 1
			}
			call("PostMessageW", h, 16, 0, 0)
		case 103:
			if w>>16 == 0x300 {
				list()
			}
		case 104:
			if w>>16 == 1 && !busy {
				i := int(msg(104, 0x188, 0, 0))
				if i >= 0 && i < len(indices) {
					if selected != indices[i] {
						picture(nil)
						available = nil
						messageRefs = nil
						scrolled = 0
						refreshView()
						clearReply()
						set(108, "")
						set(107, "")
					}
					selected = indices[i]
					request("read")
				}
			}
		case 105:
			if selected >= 0 {
				request("read")
			} else {
				request("list")
			}
		case 106:
			if server != "" && stage == "" {
				if ask("Отключить " + server + "?") {
					server = ""
					status()
					set(119, "Прямое соединение")
				}
			} else {
				n := popup([]string{"TG WS  •  127.0.0.1:1443", "TG WS  •  127.0.0.1:1444"})
				if n >= 0 {
					offer(1443 + n)
				}
			}
		case 131:
			if stage == "qr" && cancel != nil {
				enable(131, false)
				cancel()
			} else if stage == "" {
				authStart(true)
			}
		case 118:
			authStart(false)
		case 109, 1:
			if stage != "ready" {
				authStart(false)
			} else if selected >= 0 && strings.TrimSpace(get(108)) != "" {
				sendText()
			}
		}
	case 16:
		if cancel != nil {
			cancel()
		}
		call("EndDialog", h, 1)
	default:
		return 0
	}
	return 1
}
func main() {
	if len(os.Args) == 2 && os.Args[1] == "--media-test" {
		os.Exit(mediaCheck())
	}
	runtime.LockOSThread()
	initStyle()
	if len(os.Args) == 2 && (os.Args[1] == "--socks=1443" || os.Args[1] == "--socks=1444") {
		old := call("FindWindowW", str("#32770"), str("DimoGram"))
		if old != 0 {
			n, _ := strconv.Atoi(os.Args[1][8:])
			call("PostMessageW", old, 0x8002, uintptr(n), 0)
			return
		}
	}
	module, _, _ := syscall.NewLazyDLL("kernel32.dll").NewProc("GetModuleHandleW").Call(0)
	r := call("DialogBoxParamW", module, 100, 0, syscall.NewCallback(proc), 0)
	if done != nil {
		select {
		case <-done:
		case <-time.After(4 * time.Second):
		}
	}
	if r != 1 {
		os.Exit(2)
	}
	if restart != 0 {
		path, _ := os.Executable()
		child(nil, path, filepath.Dir(path), fmt.Sprintf("--socks=%d", restart))
	}
}
