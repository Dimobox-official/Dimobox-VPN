package main

import (
	"fmt"
	"os"
	"runtime"
	"strings"
	"syscall"
	"time"
	"unsafe"
)

func choose(saving bool) string { return chooseOwner(h, saving) }
func chooseOwner(owner uintptr, saving bool) string {
	var buf [1024]uint16
	var data struct {
		Size, Owner uint32
		Before      [5]uint32
		File        *uint16
		Max         uint32
		Rest        [4]uint32
		Flags       uint32
		End         [5]uint32
	}
	data.Size = 76
	data.Owner = uint32(owner)
	data.File = &buf[0]
	data.Max = 1024
	data.Flags = 0x80000 | 0x800 | 8 | 4
	name := "GetOpenFileNameW"
	if saving {
		name = "GetSaveFileNameW"
	} else {
		data.Flags |= 0x1000
	}
	ok, _, _ := syscall.NewLazyDLL("comdlg32.dll").NewProc(name).Call(uintptr(unsafe.Pointer(&data)))
	runtime.KeepAlive(&buf)
	if ok == 0 {
		return ""
	}
	return syscall.UTF16ToString(buf[:])
}
func popup(names []string) int { return popupOwner(h, names) }
func popupOwner(owner uintptr, names []string) int {
	m := call("CreatePopupMenu")
	defer call("DestroyMenu", m)
	for i, name := range names {
		p := ptr(strings.ReplaceAll(name, "&", "&&"))
		call("AppendMenuW", m, 0, uintptr(i+1), uintptr(unsafe.Pointer(p)))
		runtime.KeepAlive(p)
	}
	var pt [2]int32
	call("GetCursorPos", uintptr(unsafe.Pointer(&pt[0])))
	return int(call("TrackPopupMenu", m, 0x102, uintptr(pt[0]), uintptr(pt[1]), 0, owner, 0)) - 1
}
func more() {
	call("KillTimer", h, 1)
	defer call("SetTimer", h, 1, 15000, 0)
	if stage != "ready" {
		n := popup([]string{"Оформление и жесты…", "Открыть медиа с диска…"})
		if n == 1 {
			localView()
		}
		if n == 0 {
			editTheme()
		}
		return
	}
	names := []string{"Обновить список чатов", "Оформление и жесты…", "Мои подарки", "Эмодзи-статус…", "Убрать эмодзи-статус"}
	if selected >= 0 {
		names = append(names, "Отправить фото или файл…", "Эмодзи…", "Записать голосовое…", "Записать кружок…", "Недавние стикеры…", "Избранные стикеры…", "Premium-эмодзи…", "Открыть вложение…", "Сохранить вложение…", "Найти стикеры по эмодзи…", "Эмодзи рядом с именем…")
	}
	if selected >= 0 {
		names = append(names, "Наборы стикеров…", "Наборы эмодзи…", "Сообщение • ответ, реакция, эмодзи…", map[bool]string{true: "Показывать пузырьки", false: "Текстовый режим"}[textView])
	}
	base := len(names)
	if selected >= 0 {
		names = append(names, "О чате • участники и команды бота", "История аватарок…")
		if channelOpen {
			names = append(names, "Подписаться или вступить…", "Отписаться или выйти…")
		}
	}
	names = append(names, "Открыть ссылку из строки поиска…")
	idx := popup(names)
	if idx == len(names)-1 {
		s := strings.TrimSpace(get(103))
		if s == "" {
			notify("Вставьте @имя или ссылку t.me в поиск чатов, затем выберите этот пункт.")
			call("SetFocus", item(103))
			return
		}
		queue("link", s, 0)
		return
	}
	if idx >= base && idx < len(names)-1 {
		k := []string{"about", "album", "join", "leave"}[idx-base]
		if k == "join" && !ask("Вступить или подписаться на «"+titles[selected]+"»?") {
			return
		}
		if k == "leave" && !ask("Выйти из «"+titles[selected]+"»? Доступ к закрытому чату может быть потерян.") {
			return
		}
		queue(k, "", selected)
		return
	}
	mediaAction(idx)
}
func mediaAction(idx int) {
	call("KillTimer", h, 1)
	defer call("SetTimer", h, 1, 15000, 0)
	if busy || idx < 0 {
		return
	}
	switch idx {
	case 0:
		if stage == "ready" {
			request("list")
		}
	case 1:
		editTheme()
	case 2:
		queue("gifts", "", 0)
	case 3:
		queue("status", "", 0)
	case 4:
		if ask("Убрать текущий эмодзи-статус профиля?") {
			queue("clearStatus", "", 0)
		}
	case 5:
		path := choose(false)
		if path == "" {
			return
		}
		s, e := os.Stat(path)
		if e != nil || !s.Mode().IsRegular() || s.Size() > 64<<20 {
			set(102, "   Выберите файл до 64 МБ")
			return
		}
		if !ask("Отправить файл в чат «" + titles[selected] + "»?\n" + path) {
			return
		}
		locked(true)
		set(102, "   Отправка…")
		commands <- command{"file", path, selected}
	case 6:
		if icon := icons(); icon != "" {
			set(108, get(108)+icon)
			call("SetFocus", item(108))
			msg(108, 0xb1, 0xffffffff, 0xffffffff)
		}
	case 7:
		record("voice")
	case 8:
		record("round")
	case 9:
		n := popup([]string{"Недавние", "Избранные", "Наборы стикеров", "Наборы эмодзи", "Поиск по эмодзи"})
		if n >= 0 {
			if n == 4 {
				mediaAction(14)
			} else {
				queue([]string{"stickers", "fav", "packs", "emojiPacks"}[n], "", 0)
			}
		}
	case 16:
		queue("packs", "", 0)
	case 17:
		queue("emojiPacks", "", 0)
	case 19:
		textView = !textView
		refreshView()
	case 18:
		messageMenu()
	case 10:
		queue("fav", "", 0)
	case 11:
		queue("custom", "", 0)
	case 14:
		if icon := icons(); icon != "" {
			queue("byEmoji", icon, 0)
		}
	case 15:
		queue("profileEmoji", "", selected)
	case 12, 13:
		var labels []string
		var refs []int
		for i, x := range available {
			if idx == 12 && x.kind == "" {
				continue
			}
			labels = append(labels, fmt.Sprintf("%02d • %s", i+1, x.label))
			refs = append(refs, i)
		}
		if len(labels) == 0 {
			notify("Нет доступных вложений этого типа.")
			return
		}
		n := popup(labels)
		if n < 0 {
			return
		}
		if idx == 12 {
			queue("play", "", refs[n])
			return
		}
		path := choose(true)
		if path == "" {
			return
		}
		locked(true)
		set(102, "   Загрузка…")
		commands <- command{"save", path, refs[n]}
	}
}
func duration(k string) time.Duration {
	if k == "file" || k == "save" || k == "play" || k == "voice" || k == "round" {
		return 5 * time.Minute
	}
	return 22 * time.Second
}
