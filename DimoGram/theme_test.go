package main

import (
	"encoding/json"
	"fmt"
	"github.com/gotd/td/tg"
	"golang.org/x/sys/windows/registry"
	"image"
	"image/png"
	"os"
	"runtime"
	"syscall"
	"testing"
	"unsafe"
)

func TestStyle(t *testing.T) {
	for i, s := range [][3]int{{5, 0, 2195}, {5, 1, 2600}, {6, 1, 7601}, {6, 3, 9600}, {10, 0, 19045}, {10, 0, 22631}} {
		if styleFor(s[0], s[1], s[2]) != i {
			t.Fatal(s)
		}
	}
	p := defaults
	p.Theme = 10
	if resolved(p, 20) != schemes[1] || resolved(p, 7) != schemes[0] || resolved(p, 6) != schemes[1] || resolved(p, 19) != schemes[0] {
		t.Fatal("clock")
	}
	path := fmt.Sprintf("Software\\DimoGramTest%d", os.Getpid())
	defer registry.DeleteKey(registry.CURRENT_USER, path)
	for i := range names {
		p.Theme = i
		p.Custom = scheme{0x114422, 0x003366, 0xfefefe}
		if writePrefs(path, p) != nil || readPrefs(path) != p {
			t.Fatal(i)
		}
	}
	p.Size = 48
	b, _ := json.Marshal(p)
	if _, ok := parsePrefs(b); ok {
		t.Fatal("invalid font size")
	}
	for _, v := range schemes {
		for _, c := range []uint32{v.Background, v.Accent, v.Panel} {
			x := lightness(c)
			ratio := (x + .05) / .05
			if textInk(c) > 0 {
				ratio = 1.05 / (x + .05)
			}
			if ratio < 4.5 {
				t.Fatal(c, ratio)
			}
		}
	}
}
func TestGestures(t *testing.T) {
	if detectSwipe(100, 10) != 1 || detectSwipe(-100, 10) != -1 || detectSwipe(62, 0) != 0 || detectSwipe(90, 60) != 0 {
		t.Fatal("gesture")
	}
}
func TestPermissions(t *testing.T) {
	all := []tg.AvailableReaction{{Reaction: "👍"}, {Premium: true, Reaction: "⭐"}, {Inactive: true, Reaction: "!"}}
	for _, p := range []bool{false, true} {
		a := optionsFor(&tg.ChatReactionsNone{}, all, p)
		if len(a.items) != 0 || a.custom {
			t.Fatal("disabled")
		}
		a = optionsFor(&tg.ChatReactionsAll{AllowCustom: true}, all, p)
		if a.custom != p || len(a.items) != map[bool]int{true: 2, false: 1}[p] {
			t.Fatal("premium")
		}
		a.mine = []tg.ReactionClass{&tg.ReactionEmoji{Emoticon: "👍"}}
		if added, e := a.next("👍"); e != nil || len(added) > 0 {
			t.Fatal("toggle")
		}
		if _, e := a.next("!"); e == nil {
			t.Fatal("inactive")
		}
		if p {
			if both, e := a.next("⭐"); e != nil || len(both) != 2 {
				t.Fatal("preserve")
			}
		}
	}
}
func captureUI(t *testing.T, d uintptr, path string) {
	dc := call("GetDC", d)
	defer call("ReleaseDC", d, dc)
	mem := gc("CreateCompatibleDC", dc)
	defer gc("DeleteDC", mem)
	var r rect
	call("GetClientRect", d, uintptr(unsafe.Pointer(&r)))
	w, hg := int(r.R), int(r.B)
	info := [10]uint32{40, uint32(w), uint32(-hg), 0x200001}
	var data uintptr
	bm := gc("CreateDIBSection", dc, uintptr(unsafe.Pointer(&info[0])), 0, uintptr(unsafe.Pointer(&data)), 0, 0)
	if data == 0 {
		t.Fatal("bitmap")
	}
	defer gc("DeleteObject", bm)
	defer gc("SelectObject", mem, gc("SelectObject", mem, bm))
	neg := int32(-16000)
	call("SetWindowPos", d, 0, uintptr(neg), uintptr(neg), 0, 0, 0x55)
	call("PrintWindow", d, mem, 1)
	gc("GdiFlush")
	b := unsafe.Slice((*byte)(unsafe.Pointer(data)), 4*w*hg)
	im := image.NewRGBA(image.Rect(0, 0, w, hg))
	for i := 0; i < len(b); i += 4 {
		im.Pix[i] = b[i+2]
		im.Pix[i+1] = b[i+1]
		im.Pix[i+2] = b[i]
		im.Pix[i+3] = 255
	}
	f, e := os.Create(path)
	if e != nil {
		t.Fatal(e)
	}
	defer f.Close()
	png.Encode(f, im)
}
func TestWindowsUI(t *testing.T) {
	if os.Getenv("DG_PREVIEW") == "" {
		t.Skip()
	}
	runtime.LockOSThread()
	defer runtime.UnlockOSThread()
	initStyle()
	mod, _, _ := syscall.NewLazyDLL("kernel32.dll").NewProc("GetModuleHandleW").Call(0)
	for _, n := range []int{1, 2, 3, 5} {
		desktop = n
		stage = ""
		selected = -1
		d := call("CreateDialogParamW", mod, 100, 0, syscall.NewCallback(proc), 0)
		if d == 0 {
			t.Fatal("dialog")
		}
		settings = defaults
		settings.Theme = 9
		colors()
		captureUI(t, d, fmt.Sprintf("../../work/skin%d.png", n))
		if n == 5 {
			e := call("CreateDialogParamW", mod, 300, d, themeProc, 0)
			if e == 0 {
				t.Fatal("themes")
			}
			captureUI(t, e, "../../work/skins.png")
			call("DestroyWindow", e)
			themeWindow = 0
		}
		{
			handle(result{kind: "list", snippets: []string{"Заметки к поездке", "Новая версия", "Встречаемся в шесть?", "Фотография", "Новые публикации"}, titles: []string{"Избранное", "Команда проекта", "Виктория", "Дизайн", "Новости"}})
			selected = 1
			msg(104, 0x186, 1, 0)
			handle(result{kind: "read", text: "Команда проекта    10:34\r\nОбновление готово. Посмотрите новую тему.\r\n\r\nВы    10:35\r\nУже проверяю.\r\n\r\n", messages: []messageRef{{id: 1, name: "Команда проекта", text: "Обновление готово. Посмотрите новую тему.", date: "10:34"}, {id: 2, out: true, name: "Вы", text: "Уже проверяю.", offset: 60, date: "10:35"}}})
			captureUI(t, d, fmt.Sprintf("../../work/skinChat%d.png", n))
			if len(areas) != 2 {
				t.Fatal("bubble layout", len(areas))
			}
		}
		call("DestroyWindow", d)
	}
}
