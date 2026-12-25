package main

import (
	"context"
	"crypto/rand"
	"dimogram/internal/access"
	"encoding/binary"
	"fmt"
	"github.com/gotd/td/telegram"
	"github.com/gotd/td/telegram/dcs"
	"github.com/gotd/td/tg"
	"golang.org/x/net/proxy"
	"net"
	"os"
	"path/filepath"
	"rsc.io/qr"
	"strconv"
	"strings"
	"time"
)

type command struct {
	kind, text string
	index      int
}
type result struct {
	channel    bool
	qr         *qr.Code
	expires    time.Time
	snippets   []string
	reactions  reactionPanel
	messages   []messageRef
	number     int
	play       *playback
	dir        string
	image      []byte
	sub        string
	files      []attachment
	kind, text string
	titles     []string
}

var commands = make(chan command, 1)

func connect(ctx context.Context, id int, hash, phone, server string) {
	opt := telegram.Options{NoUpdates: true, Device: telegram.DeviceConfig{DeviceModel: "PC", SystemVersion: "Windows", AppVersion: "DimoGram 0.4.2"}}
	if server != "" {
		d, e := proxy.SOCKS5("tcp", server, nil, &net.Dialer{Timeout: 12 * time.Second})
		if e != nil {
			post(result{kind: "fail", text: "Ошибка SOCKS5"})
			return
		}
		opt.Resolver = dcs.Plain(dcs.PlainOptions{Dial: d.(proxy.ContextDialer).DialContext})
	}
	var ch <-chan struct{}
	if phone == "" {
		ch = access.Options(&opt)
	}
	client := telegram.NewClient(id, hash, opt)
	err := client.Run(ctx, func(ctx context.Context) error {
		a := client.API()
		e := access.Login(ctx, client, phone, ch, func(kind, text string) (string, error) {
			post(result{kind: kind, text: text})
			select {
			case <-ctx.Done():
				return "", ctx.Err()
			case q := <-commands:
				return q.text, nil
			}
		}, func(code *qr.Code, expires time.Time) { post(result{kind: "qr", qr: code, expires: expires}) })
		if e != nil {
			return e
		}
		defer func() {
			c, cancel := context.WithTimeout(context.Background(), 3*time.Second)
			defer cancel()
			_, _ = a.AuthLogOut(c)
		}()
		var list []chat
		var photos []attachment
		var files []attachment
		var picks []pick
		var packs []tg.StickerSet
		var reactions reactionPanel
		var historyRefs []messageRef
		last := -1
		q := command{kind: "list"}
		for {
			c, cancel := context.WithTimeout(ctx, duration(q.kind))
			var out result
			switch q.kind {
			case "about", "join", "leave", "album":
				if q.index < 0 || q.index >= len(list) {
					out.kind = "notice"
					out.text = "Выберите чат."
					break
				}
				if q.kind == "album" {
					photos, e = album(c, a, list[q.index])
					out.kind = "album"
					for _, p := range photos {
						out.titles = append(out.titles, p.label)
					}
				} else {
					out.kind = "notice"
					out.text, e = details(c, a, list[q.index], q.kind)
				}
			case "link":
				var v chat
				v, out.text, e = resolvePublic(c, a, q.text)
				out.kind = "notice"
				if e == nil && v.peer != nil {
					list = append(list, v)
					out.kind = "list"
					out.number = len(list)
					for _, it := range list {
						out.titles = append(out.titles, it.name)
						out.snippets = append(out.snippets, it.last)
					}
				}
			case "list":
				next, err := dialogs(c, a)
				e = err
				if err == nil {
					list = next
					last = -1
					out.kind = "list"
					for _, v := range list {
						out.titles = append(out.titles, v.name)
						out.snippets = append(out.snippets, v.last)
					}
				}
			case "reactions", "quickReaction":
				if q.index < 0 || q.index >= len(list) {
					cancel()
					return fmt.Errorf("chat")
				}
				mid, _ := strconv.Atoi(q.text)
				reactions, e = panel(c, a, list[q.index], mid, q.index, historyRefs)
				out.kind = q.kind
				out.reactions = reactions
			case "customReaction":
				did, _ := strconv.ParseInt(strings.TrimPrefix(q.text, "#"), 10, 64)
				var ds []tg.DocumentClass
				ds, e = a.MessagesGetCustomEmojiDocuments(c, []int64{did})
				out.kind = "notice"
				out.text = "Реакция недоступна."
				if e == nil && len(ds) > 0 {
					if d, ok := ds[0].(*tg.Document); ok {
						out, _ = preview(c, a, d)
						out.kind = "confirmReaction"
						out.text = q.text
						out.reactions = reactions
					}
				}
			case "gifts":
				out.kind = "notice"
				out.text, e = gifts(c, a)
			case "packs", "emojiPacks", "packsReaction":
				var r tg.MessagesAllStickersClass
				if q.kind == "packs" {
					r, e = a.MessagesGetAllStickers(c, 0)
				} else {
					r, e = a.MessagesGetEmojiStickers(c, 0)
				}
				packs = nil
				out.kind = q.kind
				if v, ok := r.(*tg.MessagesAllStickers); ok {
					packs = v.Sets
					for _, p := range packs {
						out.titles = append(out.titles, p.Title)
					}
				}
			case "pack":
				if q.index < 0 || q.index >= len(packs) {
					cancel()
					return fmt.Errorf("pack")
				}
				s := packs[q.index]
				var r tg.MessagesStickerSetClass
				r, e = a.MessagesGetStickerSet(c, &tg.MessagesGetStickerSetRequest{Stickerset: &tg.InputStickerSetID{ID: s.ID, AccessHash: s.AccessHash}})
				out.kind = "stickers"
				if q.text == "emojiPacks" {
					out.kind = "custom"
				}
				picks = nil
				if v, ok := r.(*tg.MessagesStickerSet); ok {
					picks = entries(v.Documents, out.kind == "custom" || q.text == "packsReaction")
					if q.text == "packsReaction" && reactions.custom {
						out.kind = "reactionPicks"
					}
				}
				for _, x := range picks {
					out.titles = append(out.titles, x.label)
				}
			case "messageEmoji":
				id, _ := strconv.ParseInt(q.text, 10, 64)
				var ds []tg.DocumentClass
				ds, e = a.MessagesGetCustomEmojiDocuments(c, []int64{id})
				out.kind = "notice"
				out.text = "Эмодзи недоступен."
				if e == nil && len(ds) > 0 {
					if d, ok := ds[0].(*tg.Document); ok {
						out, e = preview(c, a, d)
						out.kind = "player"
					}
				}
			case "byEmoji":
				var r tg.MessagesStickersClass
				r, e = a.MessagesGetStickers(c, &tg.MessagesGetStickersRequest{Emoticon: q.text})
				picks = nil
				if v, ok := r.(*tg.MessagesStickers); ok {
					picks = entries(v.Stickers, false)
				}
				out.kind = "stickers"
				for _, v := range picks {
					out.titles = append(out.titles, v.label)
				}
			case "profileEmoji":
				e = nil
				out.kind = "notice"
				out.text = "Для этого чата нет доступного эмодзи-статуса."
				if q.index >= 0 && q.index < len(list) && list[q.index].emoji != 0 {
					var docs []tg.DocumentClass
					docs, e = a.MessagesGetCustomEmojiDocuments(c, []int64{list[q.index].emoji})
					if e == nil && len(docs) > 0 {
						if d, ok := docs[0].(*tg.Document); ok {
							out, e = preview(c, a, d)
							out.kind = "player"
						}
					}
				}
			case "stickers", "fav", "custom", "status":
				picks, e = choices(c, a, q.kind)
				out.kind = q.kind
				for _, x := range picks {
					out.titles = append(out.titles, x.label)
				}
			case "preview":
				if q.index < 0 || q.index >= len(picks) {
					cancel()
					return fmt.Errorf("selection")
				}
				p := picks[q.index]
				out, _ = preview(c, a, p.doc)
				out.kind = "confirm"
				out.sub = q.text
				out.text = p.label
				out.number = q.index
				if q.text == "reactionPicks" && reactions.custom {
					z := &tg.ReactionCustomEmoji{DocumentID: p.doc.ID}
					key := reactionKey(z)
					reactions.items = append(reactions.items, reactionOption{key, p.label, z})
					out.kind = "confirmReaction"
					out.text = key
					out.reactions = reactions
				}
				e = nil
			case "setStatus", "clearStatus":
				var status tg.EmojiStatusClass = &tg.EmojiStatusEmpty{}
				if q.kind == "setStatus" {
					i, _ := strconv.Atoi(q.text)
					if i < 0 || i >= len(picks) {
						cancel()
						return fmt.Errorf("status")
					}
					status = &tg.EmojiStatus{DocumentID: picks[i].doc.ID}
				}
				var ok bool
				ok, e = a.AccountUpdateEmojiStatus(c, status)
				out.kind = "notice"
				out.text = "Статус изменён."
				if !ok {
					out.text = "Статус не изменён."
				}
			case "play", "photoPlay":
				items := files
				if q.kind == "photoPlay" {
					items = photos
				}
				if q.index < 0 || q.index >= len(items) {
					cancel()
					return fmt.Errorf("media")
				}
				var dir string
				dir, e = os.MkdirTemp("", "DimoGram-")
				if e == nil {
					x := items[q.index]
					p := &playback{kind: x.kind, file: filepath.Join(dir, "input.bin")}
					e = save(c, a, x, p.file)
					if e == nil {
						e = prepare(c, p)
					}
					if e != nil {
						os.RemoveAll(dir)
					} else {
						out.kind = "player"
						out.play = p
						out.dir = dir
					}
				}
			case "save":
				if q.index < 0 || q.index >= len(files) {
					cancel()
					return fmt.Errorf("attachment")
				}
				e = save(c, a, files[q.index], q.text)
				out.kind = "saved"
			case "read", "send", "file", "voice", "round", "emojiSend", "stickerSend", "reply", "react":
				if q.index < 0 || q.index >= len(list) {
					cancel()
					return fmt.Errorf("selection")
				}
				dest := list[q.index]
				e = nil
				if q.kind == "react" || q.kind == "reply" {
					key, body, _ := strings.Cut(q.text, "|")
					id, _ := strconv.Atoi(key)
					if q.kind == "react" {
						if id != reactions.msg || q.index != reactions.chat {
							cancel()
							return fmt.Errorf("stale reaction")
						}
						var values []tg.ReactionClass
						values, e = reactions.next(body)
						if e == nil {
							req := &tg.MessagesSendReactionRequest{Peer: dest.peer, MsgID: id, AddToRecent: len(values) > 0}
							req.SetReaction(values)
							_, e = a.MessagesSendReaction(c, req)
						}
					} else {
						var n int64
						e = binary.Read(rand.Reader, binary.LittleEndian, &n)
						if e == nil {
							_, e = a.MessagesSendMessage(c, &tg.MessagesSendMessageRequest{Peer: dest.peer, Message: body, RandomID: n, ReplyTo: &tg.InputReplyToMessage{ReplyToMsgID: id}})
						}
					}
				} else if q.kind == "emojiSend" || q.kind == "stickerSend" {
					i, _ := strconv.Atoi(q.text)
					if i < 0 || i >= len(picks) {
						cancel()
						return fmt.Errorf("pick")
					}
					e = sendPick(c, a, dest, q.kind, picks[i])
				} else if q.kind != "read" {
					var n int64
					e = binary.Read(rand.Reader, binary.LittleEndian, &n)
					if q.kind == "voice" || q.kind == "round" {
						path, sec, err := recording(c, q.kind, q.text)
						if err != nil {
							e = err
						} else if e == nil {
							e = upload(c, a, dest.peer, path, n, q.kind, sec)
						}
						os.RemoveAll(filepath.Dir(path))
					} else if e == nil && q.kind == "file" {
						e = upload(c, a, dest.peer, q.text, n, q.kind, 0)
					} else if e == nil {
						_, e = a.MessagesSendMessage(c, &tg.MessagesSendMessageRequest{Peer: dest.peer, Message: q.text, RandomID: n})
					}
				}
				if e == nil {
					out.kind = q.kind
					out.text, e = history(c, a, dest, &out.files, &out.messages)
					out.channel = dest.channel
					out.sub = dest.status
					if dest.emoji != 0 {
						out.sub = "✦ " + out.sub
					}
					if e == nil && last != q.index {
						out.image = avatar(c, a, dest)
						last = q.index
					}
					if e == nil {
						files = out.files
						historyRefs = out.messages
					}
					if e != nil && q.kind != "read" {
						out.text = "Отправлено. Нажмите «Обновить» для загрузки истории."
						e = nil
					}
				}
			}
			cancel()
			if e != nil {
				out = result{kind: "error", text: problem(e)}
				if q.kind == "play" {
					out.text = "Не удалось загрузить или открыть медиа."
				}
				if q.kind == "save" {
					out.text = "Не удалось сохранить. Укажите новое имя файла."
				}
			}
			post(out)
			select {
			case <-ctx.Done():
				return ctx.Err()
			case q = <-commands:
			}
		}
	})
	if ctx.Err() == nil && err != nil {
		post(result{kind: "fail", text: problem(err)})
	}
}
