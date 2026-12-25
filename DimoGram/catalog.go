package main

import (
	"os"
	"strconv"
)

func notify(s string) { call("MessageBoxW", h, str(s), str("DimoGram"), 64) }
func queue(k, t string, i int) {
	if busy || stage != "ready" {
		return
	}
	locked(true)
	set(102, "   Загрузка…")
	commands <- command{k, t, i}
}
func catalogUI(r result) {
	if len(r.titles) == 0 {
		notify("Список пуст.")
		return
	}
	call("KillTimer", h, 1)
	defer call("SetTimer", h, 1, 15000, 0)
	n := popup(r.titles)
	if n < 0 {
		return
	}
	queue("preview", r.kind, n)
}
func confirmItem(r result) {
	if r.play != nil {
		mediaDialog(r.play)
		os.RemoveAll(r.dir)
	}
	n := r.number
	id := strconv.Itoa(n)
	r.kind = r.sub
	prefix := ""
	if r.play == nil {
		prefix = "Предпросмотр недоступен.\n"
	}
	if r.kind == "status" {
		if ask(prefix + "Установить статус " + r.text + " для профиля?") {
			queue("setStatus", id, 0)
		}
		return
	}
	if selected < 0 {
		return
	}
	k := "stickerSend"
	if r.kind == "custom" {
		k = "emojiSend"
	}
	if ask(prefix + "Отправить " + r.text + " в чат «" + titles[selected] + "»?") {
		queue(k, id, selected)
	}
}
