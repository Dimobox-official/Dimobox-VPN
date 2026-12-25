package main

import (
	"context"
	"crypto/rand"
	"encoding/binary"
	"errors"
	"fmt"
	"github.com/gotd/td/telegram"
	"github.com/gotd/td/telegram/auth"
	"github.com/gotd/td/telegram/dcs"
	"github.com/gotd/td/tg"
	"github.com/gotd/td/tgerr"
	"golang.org/x/net/proxy"
	"net"
	"os"
	"path/filepath"
	"strconv"
	"strings"
	"time"
	"unicode/utf16"
)

type chat struct {
	last      string
	emoji     int64
	photo     int64
	status    string
	protected bool
	name      string
	peer      tg.InputPeerClass
}
type command struct {
	kind, text string
	index      int
}
type result struct {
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

func problem(err error) string {
	if e, ok := tgerr.As(err); ok {
		return "Telegram • " + e.Type
	}
	return "Нет ответа. Проверьте подключение и часы компьютера."
}
func dialogs(ctx context.Context, a *tg.Client) ([]chat, error) {
	d, err := a.MessagesGetDialogs(ctx, &tg.MessagesGetDialogsRequest{OffsetPeer: &tg.InputPeerEmpty{}, Limit: 100})
	if err != nil {
		return nil, err
	}
	data, ok := d.AsModified()
	if !ok {
		return nil, nil
	}
	users := map[int64]chat{}
	groups := map[int64]chat{}
	channels := map[int64]chat{}
	for _, v := range data.GetUsers() {
		if u, ok := v.(*tg.User); ok {
			name := strings.TrimSpace(u.FirstName + " " + u.LastName)
			if u.Self {
				name = "Избранное"
			}
			if name == "" {
				name = "@" + u.Username
			}
			if u.Premium {
				name += " ★"
			}
			if _, ok := u.EmojiStatus.(*tg.EmojiStatusCollectible); ok {
				name += " ◇"
			}
			c := chat{name: name, peer: &tg.InputPeerUser{UserID: u.ID, AccessHash: u.AccessHash}, status: statusName(u)}
			switch s := u.EmojiStatus.(type) {
			case *tg.EmojiStatus:
				c.emoji = s.DocumentID
			case *tg.EmojiStatusCollectible:
				c.emoji = s.DocumentID
			}
			if p, ok := u.Photo.(*tg.UserProfilePhoto); ok {
				c.photo = p.PhotoID
			}
			users[u.ID] = c
		}
	}
	for _, v := range data.GetChats() {
		switch g := v.(type) {
		case *tg.Chat:
			c := chat{name: g.Title, peer: &tg.InputPeerChat{ChatID: g.ID}, protected: g.Noforwards}
			if p, ok := g.Photo.(*tg.ChatPhoto); ok {
				c.photo = p.PhotoID
			}
			groups[g.ID] = c
		case *tg.Channel:
			c := chat{name: g.Title, peer: &tg.InputPeerChannel{ChannelID: g.ID, AccessHash: g.AccessHash}, protected: g.Noforwards}
			if p, ok := g.Photo.(*tg.ChatPhoto); ok {
				c.photo = p.PhotoID
			}
			channels[g.ID] = c
		}
	}
	type topKey struct {
		id      int
		channel int64
	}
	tops := map[topKey]string{}
	for _, v := range data.GetMessages() {
		if m, ok := v.(*tg.Message); ok {
			k := topKey{id: m.ID}
			if p, yes := m.PeerID.(*tg.PeerChannel); yes {
				k.channel = p.ChannelID
			}
			s := m.Message
			if s == "" {
				s = describe(m).label
			}
			if m.Out && s != "" {
				s = "Вы: " + s
			}
			tops[k] = strings.Join(strings.Fields(s), " ")
		}
	}
	var list []chat
	for _, v := range data.GetDialogs() {
		d, ok := v.(*tg.Dialog)
		if !ok {
			continue
		}
		var c chat
		switch p := d.Peer.(type) {
		case *tg.PeerUser:
			c = users[p.UserID]
		case *tg.PeerChat:
			c = groups[p.ChatID]
		case *tg.PeerChannel:
			c = channels[p.ChannelID]
		}
		k := topKey{id: d.TopMessage}
		if p, ok := d.Peer.(*tg.PeerChannel); ok {
			k.channel = p.ChannelID
		}
		c.last = tops[k]
		if c.last == "" {
			c.last = c.status
		}
		if d.UnreadCount > 0 {
			c.last = fmt.Sprintf("• %d   %s", d.UnreadCount, c.last)
		}
		if c.peer != nil {
			list = append(list, c)
		}
	}
	return list, nil
}
func history(ctx context.Context, a *tg.Client, c chat, files *[]attachment, refs *[]messageRef) (string, error) {
	r, e := a.MessagesGetHistory(ctx, &tg.MessagesGetHistoryRequest{Peer: c.peer, Limit: 40})
	if e != nil {
		return "", e
	}
	data, ok := r.AsModified()
	if !ok {
		return "", nil
	}
	names := map[int64]string{}
	for _, u := range data.GetUsers() {
		if v, ok := u.(*tg.User); ok {
			names[v.ID] = v.FirstName
		}
	}
	var b strings.Builder
	msgs := data.GetMessages()
	for i := len(msgs) - 1; i >= 0; i-- {
		if svc, ok := msgs[i].(*tg.MessageService); ok {
			switch svc.Action.(type) {
			case *tg.MessageActionGiftPremium, *tg.MessageActionGiftCode:
				b.WriteString("[Подарок Telegram Premium]\r\n")
			case *tg.MessageActionStarGift, *tg.MessageActionStarGiftUnique, *tg.MessageActionGiftStars:
				b.WriteString("[Подарок Telegram]\r\n")
			}
		}
		if m, ok := msgs[i].(*tg.Message); ok {
			name := c.name
			if id, ok := m.FromID.(*tg.PeerUser); ok && names[id.UserID] != "" {
				name = names[id.UserID]
			}
			if m.Out {
				name = "Вы"
			}
			text := m.Message
			x := describe(m)
			if c.protected {
				x.loc = nil
			}
			if x.label != "" {
				if x.loc != nil {
					*files = append(*files, x)
					text = fmt.Sprintf("[%d • %s] %s", len(*files), x.label, text)
				} else {
					text = "[" + x.label + "] " + text
				}
			}
			if text == "" {
				text = "[Вложение]"
			}
			ref := makeRef(m, name, text)
			ref.date = time.Unix(int64(m.Date), 0).Format("02.01 15:04")
			ref.text += summary(m)
			ref.offset = len(utf16.Encode([]rune(b.String())))
			*refs = append(*refs, ref)
			text += summary(m)
			fmt.Fprintf(&b, "%s    %s\r\n%s\r\n\r\n", name, time.Unix(int64(m.Date), 0).Format("02.01 15:04"), strings.ReplaceAll(text, "\n", "\r\n"))
		}
	}
	return b.String(), nil
}
func connect(ctx context.Context, id int, hash, phone, server string) {
	opt := telegram.Options{NoUpdates: true, Device: telegram.DeviceConfig{DeviceModel: "PC", SystemVersion: "Windows", AppVersion: "DimoGram 0.3"}}
	if server != "" {
		d, e := proxy.SOCKS5("tcp", server, nil, &net.Dialer{Timeout: 12 * time.Second})
		if e != nil {
			post(result{kind: "fail", text: "Ошибка SOCKS5"})
			return
		}
		opt.Resolver = dcs.Plain(dcs.PlainOptions{Dial: d.(proxy.ContextDialer).DialContext})
	}
	client := telegram.NewClient(id, hash, opt)
	err := client.Run(ctx, func(ctx context.Context) error {
		au := client.Auth()
		a := client.API()
		sent, e := au.SendCode(ctx, phone, auth.SendCodeOptions{})
		if e != nil {
			return e
		}
		switch s := sent.(type) {
		case *tg.AuthSentCode:
			post(result{kind: "code", text: "Введите код из Telegram"})
			select {
			case <-ctx.Done():
				return ctx.Err()
			case q := <-commands:
				_, e = au.SignIn(ctx, phone, q.text, s.PhoneCodeHash)
			}
			if errors.Is(e, auth.ErrPasswordAuthNeeded) {
				post(result{kind: "password", text: "Введите пароль двухэтапной проверки"})
				select {
				case <-ctx.Done():
					return ctx.Err()
				case q := <-commands:
					_, e = au.Password(ctx, q.text)
				}
			}
			if e != nil {
				return e
			}
		case *tg.AuthSentCodeSuccess:
		default:
			return fmt.Errorf("unsupported login")
		}
		defer func() {
			c, cancel := context.WithTimeout(context.Background(), 3*time.Second)
			defer cancel()
			_, _ = a.AuthLogOut(c)
		}()
		var list []chat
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
			case "play":
				if q.index < 0 || q.index >= len(files) {
					cancel()
					return fmt.Errorf("media")
				}
				var dir string
				dir, e = os.MkdirTemp("", "DimoGram-")
				if e == nil {
					x := files[q.index]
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
