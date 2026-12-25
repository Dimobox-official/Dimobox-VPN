package main

import (
	"context"
	"crypto/rand"
	"encoding/binary"
	"fmt"
	"github.com/gotd/td/tg"
	"os"
	"strconv"
	"strings"
	"time"
	"unicode/utf16"
)

type pick struct {
	label, alt string
	doc        *tg.Document
}

func entries(docs []tg.DocumentClass, emoji bool) []pick {
	var choices []pick
	for _, v := range docs {
		d, ok := v.(*tg.Document)
		if !ok {
			continue
		}
		for _, a := range d.Attributes {
			alt := ""
			switch t := a.(type) {
			case *tg.DocumentAttributeSticker:
				if !emoji {
					alt = t.Alt
					if alt == "" {
						alt = "Стикер"
					}
				}
			case *tg.DocumentAttributeCustomEmoji:
				if emoji {
					alt = t.Alt
				}
			}
			if alt != "" {
				choices = append(choices, pick{fmt.Sprintf("%02d    %s", len(choices)+1, alt), alt, d})
				break
			}
		}
		if len(choices) >= 40 {
			break
		}
	}
	return choices
}
func choices(ctx context.Context, a *tg.Client, k string) ([]pick, error) {
	var docs []tg.DocumentClass
	switch k {
	case "fav":
		r, e := a.MessagesGetFavedStickers(ctx, 0)
		if e != nil {
			return nil, e
		}
		if v, ok := r.(*tg.MessagesFavedStickers); ok {
			docs = v.Stickers
		}
	case "stickers":
		r, e := a.MessagesGetRecentStickers(ctx, &tg.MessagesGetRecentStickersRequest{})
		if e != nil {
			return nil, e
		}
		if v, ok := r.(*tg.MessagesRecentStickers); ok {
			docs = v.Stickers
		}
		if len(docs) == 0 {
			r, e := a.MessagesGetStickers(ctx, &tg.MessagesGetStickersRequest{Emoticon: "👍"})
			if e != nil {
				return nil, e
			}
			if v, ok := r.(*tg.MessagesStickers); ok {
				docs = v.Stickers
			}
		}
	case "custom", "status":
		r, e := a.AccountGetDefaultEmojiStatuses(ctx, 0)
		if e != nil {
			return nil, e
		}
		var ids []int64
		if v, ok := r.(*tg.AccountEmojiStatuses); ok {
			for _, status := range v.Statuses {
				if s, ok := status.(*tg.EmojiStatus); ok {
					ids = append(ids, s.DocumentID)
					if len(ids) == 40 {
						break
					}
				}
			}
		}
		if len(ids) > 0 {
			docs, e = a.MessagesGetCustomEmojiDocuments(ctx, ids)
			if e != nil {
				return nil, e
			}
		}
		return entries(docs, true), nil
	}
	return entries(docs, false), nil
}
func sendPick(ctx context.Context, a *tg.Client, c chat, k string, p pick) error {
	var n int64
	if e := binary.Read(rand.Reader, binary.LittleEndian, &n); e != nil {
		return e
	}
	d := p.doc
	if k == "emojiSend" {
		ent := &tg.MessageEntityCustomEmoji{Length: len(utf16.Encode([]rune(p.alt))), DocumentID: d.ID}
		_, e := a.MessagesSendMessage(ctx, &tg.MessagesSendMessageRequest{Peer: c.peer, Message: p.alt, RandomID: n, Entities: []tg.MessageEntityClass{ent}})
		return e
	}
	media := &tg.InputMediaDocument{ID: &tg.InputDocument{ID: d.ID, AccessHash: d.AccessHash, FileReference: d.FileReference}}
	_, e := a.MessagesSendMedia(ctx, &tg.MessagesSendMediaRequest{Peer: c.peer, Media: media, RandomID: n})
	return e
}
func gifts(ctx context.Context, a *tg.Client) (string, error) {
	r, e := a.PaymentsGetSavedStarGifts(ctx, &tg.PaymentsGetSavedStarGiftsRequest{Peer: &tg.InputPeerSelf{}, Limit: 30})
	if e != nil {
		return "", e
	}
	var s strings.Builder
	fmt.Fprintf(&s, "Подарки в профиле • %d\n\n", r.Count)
	for _, v := range r.Gifts {
		title := "Подарок"
		switch g := v.Gift.(type) {
		case *tg.StarGiftUnique:
			title = fmt.Sprintf("%s #%d", g.Title, g.Num)
		case *tg.StarGift:
			if g.Title != "" {
				title = g.Title
			}
		}
		fmt.Fprintf(&s, "%s    %s\n", time.Unix(int64(v.Date), 0).Format("02.01.06"), title)
	}
	return s.String(), nil
}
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
