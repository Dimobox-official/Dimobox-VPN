package main

import (
	"github.com/gotd/td/tg"
	"strconv"
	"strings"
)

type messageRef struct {
	name, text, date string
	out              bool
	offset           int
	mine             []tg.ReactionClass
	id               int
	label            string
	emoji            []int64
}

var messageRefs []messageRef

func makeRef(m *tg.Message, name, text string) messageRef {
	s := []rune(strings.Join(strings.Fields(name+" • "+text), " "))
	if len(s) > 48 {
		s = append(s[:47], '…')
	}
	ref := messageRef{name: name, text: text, out: m.Out, id: m.ID, label: string(s)}
	for _, r := range m.Reactions.Results {
		if _, ok := r.GetChosenOrder(); ok && reactionKey(r.Reaction) != "" {
			ref.mine = append(ref.mine, r.Reaction)
		}
	}
	for _, ent := range m.Entities {
		if v, ok := ent.(*tg.MessageEntityCustomEmoji); ok {
			ref.emoji = append(ref.emoji, v.DocumentID)
		}
	}
	return ref
}
func messageMenu() {
	var choices []string
	for i := len(messageRefs) - 1; i >= 0; i-- {
		choices = append(choices, messageRefs[i].label)
	}
	if len(choices) == 0 {
		notify("Нет сообщений для выбора.")
		return
	}
	n := popup(choices)
	if n < 0 {
		return
	}
	v := messageRefs[len(messageRefs)-1-n]
	messageActions(v)
}
func messageActions(v messageRef) {
	ops := []string{"Ответить…", "Реакции…", "Быстрая реакция", "Выделить текст"}
	for i := range v.emoji {
		ops = append(ops, "Открыть Premium-эмодзи "+strconv.Itoa(i+1))
	}
	idx := popup(ops)
	if idx < 0 {
		return
	}
	switch idx {
	case -1:
		return
	case 0:
		startReply(v)
	case 1:
		openReactions(v, false)
	case 2:
		openReactions(v, true)
	case 3:
		showText(v)
	default:
		queue("messageEmoji", strconv.FormatInt(v.emoji[idx-4], 10), 0)
	}
}
