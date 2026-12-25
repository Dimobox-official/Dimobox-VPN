package main

import (
	"strconv"
	"strings"
)

func reactionMenu(p reactionPanel, quick bool) {
	if selected != p.chat {
		return
	}
	var labels, keys []string
	if len(p.mine) > 0 {
		labels = append(labels, "Убрать мои реакции")
		keys = append(keys, "clear")
	}
	if p.custom {
		labels = append(labels, "Premium • свои эмодзи…")
		keys = append(keys, "custom")
	}
	idx := -1
	for _, it := range p.items {
		t := it.title
		if p.has(it.code) {
			t = "✓  " + t
		}
		if quick && it.code == settings.Quick {
			idx = len(labels)
		}
		labels = append(labels, t)
		keys = append(keys, it.code)
	}
	if len(labels) == 0 {
		notify("В этом чате нет доступных реакций.")
		return
	}
	if idx < 0 {
		idx = popup(labels)
	}
	if idx < 0 {
		return
	}
	code := keys[idx]
	if code == "custom" {
		queue("packsReaction", "", selected)
		return
	}
	if strings.HasPrefix(code, "#") {
		queue("customReaction", code, selected)
		return
	}
	action := "Поставить реакцию " + labels[idx] + "?"
	if p.has(code) {
		action = "Убрать реакцию " + code + "?"
	}
	if code == "clear" {
		action = "Убрать свои реакции с сообщения?"
	}
	if ask(action) {
		queue("react", strconv.Itoa(p.msg)+"|"+code, p.chat)
	}
}
func openReactions(ref messageRef, quick bool) {
	k := "reactions"
	if quick {
		k = "quickReaction"
	}
	queue(k, strconv.Itoa(ref.id), selected)
}
