package main

import (
	"context"
	"fmt"
	"github.com/gotd/td/tg"
	"strconv"
	"strings"
)

type reactionOption struct {
	code, title string
	value       tg.ReactionClass
}
type reactionPanel struct {
	msg             int
	chat            int
	items           []reactionOption
	mine            []tg.ReactionClass
	custom, premium bool
}

func reactionKey(v tg.ReactionClass) string {
	switch x := v.(type) {
	case *tg.ReactionEmoji:
		return x.Emoticon
	case *tg.ReactionCustomEmoji:
		return fmt.Sprintf("#%d", x.DocumentID)
	}
	return ""
}
func summary(m *tg.Message) string {
	var tags []string
	for _, v := range m.Reactions.Results {
		s := reactionKey(v.Reaction)
		if s == "" {
			continue
		}
		if strings.HasPrefix(s, "#") {
			s = "✦"
		}
		if _, ok := v.GetChosenOrder(); ok {
			s = "✓" + s
		}
		tags = append(tags, fmt.Sprintf("%s %d", s, v.Count))
	}
	if len(tags) == 0 {
		return ""
	}
	return "\r\n" + strings.Join(tags, "    ")
}
func reactionRules(ctx context.Context, a *tg.Client, p tg.InputPeerClass) (tg.ChatReactionsClass, error) {
	var f *tg.MessagesChatFull
	var err error
	switch x := p.(type) {
	case *tg.InputPeerUser:
		return &tg.ChatReactionsAll{AllowCustom: true}, nil
	case *tg.InputPeerChat:
		f, err = a.MessagesGetFullChat(ctx, x.ChatID)
	case *tg.InputPeerChannel:
		f, err = a.ChannelsGetFullChannel(ctx, &tg.InputChannel{ChannelID: x.ChannelID, AccessHash: x.AccessHash})
	}
	if err != nil {
		return nil, err
	}
	if f != nil {
		if v, ok := f.FullChat.GetAvailableReactions(); ok {
			return v, nil
		}
	}
	return &tg.ChatReactionsNone{}, nil
}
func optionsFor(rule tg.ChatReactionsClass, all []tg.AvailableReaction, premium bool) reactionPanel {
	p := reactionPanel{premium: premium}
	ok := map[string]bool{}
	_, every := rule.(*tg.ChatReactionsAll)
	if r, yes := rule.(*tg.ChatReactionsAll); yes {
		p.custom = premium && r.AllowCustom
	}
	if r, yes := rule.(*tg.ChatReactionsSome); yes {
		for _, v := range r.Reactions {
			ok[reactionKey(v)] = true
		}
	}
	for _, v := range all {
		if v.Inactive || v.Premium && !premium || (!every && !ok[v.Reaction]) {
			continue
		}
		t := v.Reaction + "   " + v.Title
		if v.Premium {
			t += "  ★"
		}
		p.items = append(p.items, reactionOption{v.Reaction, t, &tg.ReactionEmoji{Emoticon: v.Reaction}})
	}
	if r, yes := rule.(*tg.ChatReactionsSome); yes {
		for _, v := range r.Reactions {
			if z, yes := v.(*tg.ReactionCustomEmoji); yes {
				p.items = append(p.items, reactionOption{reactionKey(z), fmt.Sprintf("Эмодзи чата • %d", len(p.items)+1), z})
			}
		}
	}
	return p
}
func panel(ctx context.Context, a *tg.Client, chat chat, id, idx int, refs []messageRef) (reactionPanel, error) {
	rule, e := reactionRules(ctx, a, chat.peer)
	if e != nil {
		return reactionPanel{}, e
	}
	self, e := a.UsersGetUsers(ctx, []tg.InputUserClass{&tg.InputUserSelf{}})
	if e != nil {
		return reactionPanel{}, e
	}
	premium := false
	if len(self) > 0 {
		if u, ok := self[0].(*tg.User); ok {
			premium = u.Premium
		}
	}
	r, e := a.MessagesGetAvailableReactions(ctx, 0)
	if e != nil {
		return reactionPanel{}, e
	}
	var all []tg.AvailableReaction
	if v, ok := r.(*tg.MessagesAvailableReactions); ok {
		all = v.Reactions
	}
	p := optionsFor(rule, all, premium)
	p.chat = idx
	p.msg = id
	for _, ref := range refs {
		if ref.id == id {
			p.mine = ref.mine
			break
		}
	}
	return p, nil
}
func (p reactionPanel) has(code string) bool {
	for _, v := range p.mine {
		if reactionKey(v) == code {
			return true
		}
	}
	return false
}
func (p reactionPanel) next(code string) ([]tg.ReactionClass, error) {
	if code == "clear" {
		return []tg.ReactionClass{}, nil
	}
	var v tg.ReactionClass
	for _, it := range p.items {
		if it.code == code {
			v = it.value
			break
		}
	}
	if v == nil {
		return nil, fmt.Errorf("reaction not available")
	}
	var out []tg.ReactionClass
	remove := p.has(code)
	if p.premium || remove {
		for _, x := range p.mine {
			if reactionKey(x) != code {
				out = append(out, x)
			}
		}
	}
	if !remove {
		out = append(out, v)
	}
	return out, nil
}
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
