package main

import (
	"encoding/json"
	"fmt"
	"golang.org/x/sys/windows/registry"
	"io"
	"math"
	"os"
	"runtime"
	"strings"
	"syscall"
	"time"
	"unsafe"
)

type scheme struct{ Background, Accent, Panel uint32 }

var schemes = []scheme{
	{0xe6f0f8, 0x2175ac, 0xffffff}, {0x142232, 0x31658c, 0x20354a}, {0x0a0a0c, 0x6046a7, 0x18181e},
	{0xe4f3ec, 0x157458, 0xfafffb}, {0xf3ebff, 0x7249aa, 0xfffcff}, {0xffede3, 0xab4435, 0xfffaf7},
	{0x112f34, 0x087d82, 0x1b4246}, {0x2d233b, 0x95578a, 0x42304f}, {0xffffff, 0x000080, 0xffffff},
}
var names = []string{"День", "Ночь", "Графит", "Мята", "Сирень", "Персик", "Лагуна", "Слива", "Классика", "Как в Windows", "День / ночь", "Своя тема"}

type preferences struct {
	Version int
	Theme   int
	Custom  scheme
	Size    int
	Swipes  bool
	Quick   string
}

var defaults = preferences{1, 9, schemes[0], 16, true, "👍"}
var settings = defaults
var active scheme
var palette [3]uintptr
var ink [3]uintptr
var editing bool
var themeWindow uintptr
var themeProc = syscall.NewCallback(themeDialog)

const settingsPath = "Software\\Dimobox\\DimoGram"

func swap(v uint32) uint32 { return (v&255)<<16 | v&0xff00 | (v>>16)&255 }
func systemScheme() scheme {
	return scheme{swap(uint32(call("GetSysColor", 15))), swap(uint32(call("GetSysColor", 13))), swap(uint32(call("GetSysColor", 5)))}
}
func resolved(p preferences, hour int) scheme {
	switch p.Theme {
	case 9:
		if desktop < modern {
			return familyScheme(desktop)
		}
		key, e := registry.OpenKey(registry.CURRENT_USER, "Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", registry.QUERY_VALUE)
		if e == nil {
			defer key.Close()
			n, _, e := key.GetIntegerValue("AppsUseLightTheme")
			if e == nil {
				if n == 0 {
					return schemes[1]
				}
				return familyScheme(desktop)
			}
		}
		return familyScheme(desktop)
	case 10:
		if hour >= 20 || hour < 7 {
			return schemes[1]
		}
		return schemes[0]
	case 11:
		return p.Custom
	}
	return schemes[p.Theme]
}
func parsePrefs(b []byte) (preferences, bool) {
	var p preferences
	if len(b) > 4096 || json.Unmarshal(b, &p) != nil || p.Version != 1 || p.Size < 12 || p.Size > 20 || p.Theme < 0 || p.Theme >= len(names) || p.Custom.Background > 0xffffff || p.Custom.Accent > 0xffffff || p.Custom.Panel > 0xffffff {
		return defaults, false
	}
	switch p.Quick {
	case "👍", "❤️", "🔥", "👏", "😁", "🎉":
	default:
		return defaults, false
	}
	return p, true
}
func readPrefs(path string) preferences {
	k, e := registry.OpenKey(registry.CURRENT_USER, path, registry.QUERY_VALUE)
	if e != nil {
		return defaults
	}
	defer k.Close()
	s, _, e := k.GetStringValue("Appearance")
	if e != nil {
		return defaults
	}
	p, _ := parsePrefs([]byte(s))
	return p
}
func writePrefs(path string, p preferences) error {
	k, _, e := registry.CreateKey(registry.CURRENT_USER, path, registry.SET_VALUE)
	if e != nil {
		return e
	}
	defer k.Close()
	b, e := json.Marshal(p)
	if e != nil {
		return e
	}
	return k.SetStringValue("Appearance", string(b))
}
func lightness(v uint32) float64 {
	f := func(n uint32) float64 {
		x := float64(n&255) / 255
		if x <= 0.04045 {
			return x / 12.92
		}
		return math.Pow((x+0.055)/1.055, 2.4)
	}
	return 0.2126*f(v>>16) + 0.7152*f(v>>8) + 0.0722*f(v)
}
func textInk(rgb uint32) uintptr {
	if lightness(rgb) > 0.179 {
		return 0
	}
	return 0xffffff
}
func colors() {
	active = resolved(settings, time.Now().Hour())
	for i, v := range []uint32{active.Background, active.Accent, active.Panel} {
		if brushes[i] != 0 {
			gc("DeleteObject", brushes[i])
		}
		v = mapped(v)
		palette[i] = uintptr(swap(v))
		ink[i] = textInk(v)
		brushes[i] = gc("CreateSolidBrush", palette[i])
	}
	old := bodyFont
	bodyFont = face(settings.Size, 400)
	nativeFrame(h)
	nativeFrame(themeWindow)
	for _, i := range []int{104, 107, 108} {
		msg(i, 0x30, bodyFont, 0)
	}
	if old != 0 {
		gc("DeleteObject", old)
	}
	call("RedrawWindow", h, 0, 0, 0x185)
	if themeWindow != 0 {
		call("RedrawWindow", themeWindow, 0, 0, 0x185)
	}
}
func ctlColor(m, w, l uintptr) uintptr {
	if m == 0x136 {
		return brushes[0]
	}
	id := call("GetDlgCtrlID", l)
	i := 0
	if id == 101 || id == 102 || id == 122 || id == 124 {
		i = 1
	}
	if id == 107 || id == 120 || m == 0x133 || m == 0x134 {
		i = 2
	}
	gc("SetTextColor", w, ink[i])
	gc("SetBkColor", w, palette[i])
	return brushes[i]
}
func editTheme() {
	if editing {
		return
	}
	editing = true
	defer func() { editing = false }()
	old := settings
	mod, _, _ := syscall.NewLazyDLL("kernel32.dll").NewProc("GetModuleHandleW").Call(0)
	r := call("DialogBoxParamW", mod, 300, h, themeProc, 0)
	themeWindow = 0
	if r != 1 {
		settings = old
		colors()
		if int32(r) == -1 {
			notify("Не удалось открыть оформление.")
		}
	}
}

var customColors [16]uint32

func chooseColor(d uintptr, v uint32) (uint32, bool) {
	var c struct {
		Size, Owner, Instance, Result uintptr
		Custom                        *uint32
		Flags, Data, Hook, Template   uintptr
	}
	c.Size = unsafe.Sizeof(c)
	c.Owner = d
	c.Result = uintptr(swap(v))
	c.Custom = &customColors[0]
	c.Flags = 3
	ok, _, _ := syscall.NewLazyDLL("comdlg32.dll").NewProc("ChooseColorW").Call(uintptr(unsafe.Pointer(&c)))
	return swap(uint32(c.Result)), ok != 0
}
func themeText(d uintptr, id int, s string) {
	p := ptr(s)
	call("SetDlgItemTextW", d, uintptr(id), uintptr(unsafe.Pointer(p)))
	runtime.KeepAlive(p)
}
func themeInfo(d uintptr, s string) { call("MessageBoxW", d, str(s), str("DimoGram"), 64) }
func themeFiles(d uintptr, save bool) {
	path := chooseOwner(d, save)
	if path == "" {
		return
	}
	if save {
		if !strings.HasSuffix(strings.ToLower(path), ".json") {
			path += ".json"
		}
		b, _ := json.MarshalIndent(settings, "", "  ")
		f, e := os.OpenFile(path, os.O_CREATE|os.O_EXCL|os.O_WRONLY, 0600)
		if e == nil {
			_, e = f.Write(b)
			err := f.Close()
			if e == nil {
				e = err
			}
		}
		if e != nil {
			themeInfo(d, "Не удалось создать файл. Укажите новое имя.")
		} else {
			themeInfo(d, "Оформление сохранено в "+path)
		}
		return
	}
	f, e := os.Open(path)
	if e != nil {
		themeInfo(d, "Не удалось прочитать файл.")
		return
	}
	defer f.Close()
	b, e := io.ReadAll(io.LimitReader(f, 4097))
	p, ok := parsePrefs(b)
	if e != nil || !ok {
		themeInfo(d, "Выберите файл оформления DimoGram в формате JSON.")
		return
	}
	settings = p
}
func themeDialog(d, m, w, l uintptr) uintptr {
	switch m {
	case 272:
		themeWindow = d
		uiFont(d, 301, 341)
	case 0x136, 0x138, 0x133, 0x134:
		return ctlColor(m, w, l)
	case 43:
		return drawItem(l)
	case 16:
		call("EndDialog", d, 0)
		return 1
	case 273:
		id := int(w & 65535)
		switch {
		case id == 1:
			if writePrefs(settingsPath, settings) != nil {
				themeInfo(d, "Не удалось сохранить настройки пользователя.")
				return 1
			}
			call("EndDialog", d, 1)
			return 1
		case id == 2:
			call("EndDialog", d, 0)
			return 1
		case id >= 310 && id < 322:
			settings.Theme = id - 310
		case id >= 330 && id <= 332:
			s := active
			v := []*uint32{&s.Background, &s.Accent, &s.Panel}[id-330]
			if x, ok := chooseColor(d, *v); ok {
				*v = x
				settings.Custom = s
				settings.Theme = 11
			}
		case id == 333:
			settings.Size = max(12, settings.Size-1)
		case id == 334:
			settings.Size = min(20, settings.Size+1)
		case id == 335:
			settings.Swipes = !settings.Swipes
		case id == 336:
			a := []string{"👍", "❤️", "🔥", "👏", "😁", "🎉"}
			if n := popupOwner(d, []string{"👍  Нравится", "❤️  Сердце", "🔥  Огонь", "👏  Аплодисменты", "😁  Улыбка", "🎉  Праздник"}); n >= 0 {
				settings.Quick = a[n]
			}
		case id == 337:
			settings = defaults
		case id == 338 || id == 339:
			themeFiles(d, id == 339)
		default:
			return 0
		}
	default:
		return 0
	}
	themeText(d, 301, "Цветовая тема  /  "+designNames[desktop])
	themeText(d, 340, fmt.Sprintf("%d", settings.Size))
	themeText(d, 335, map[bool]string{true: "Свайпы • вкл", false: "Свайпы • выкл"}[settings.Swipes])
	title := settings.Quick
	if desktop < modern {
		title = map[string]string{"👍": "Нравится", "❤️": "Сердце", "🔥": "Огонь", "👏": "Браво", "😁": "Улыбка", "🎉": "Ура"}[settings.Quick]
	}
	themeText(d, 336, "Быстро • "+title)
	colors()
	return 1
}
