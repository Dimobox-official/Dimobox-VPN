//go:build mobile

package main

import (
	"context"
	"crypto/rand"
	"dimogram/internal/access"
	"encoding/binary"
	"encoding/hex"
	"encoding/json"
	"fmt"
	"github.com/gotd/td/telegram"
	"github.com/gotd/td/tg"
	"os"
	"path/filepath"
	"rsc.io/qr"
	"strings"
	"time"
)

type request struct {
	Kind, Text, Hash string
	ID, Index        int
}
type event struct {
	Channel    bool
	Kind, Text string
	Items      []string
	IDs        []int
	Data       []string
	Until      int64
}

var enc = json.NewEncoder(os.Stdout)

func emit(e event) { _ = enc.Encode(e) }
func main() {
	ctx, stop := context.WithCancel(context.Background())
	defer stop()
	in := make(chan request, 1)
	go func() {
		d := json.NewDecoder(os.Stdin)
		defer stop()
		for {
			var q request
			if d.Decode(&q) != nil || q.Kind == "quit" {
				return
			}
			select {
			case in <- q:
			case <-ctx.Done():
				return
			}
		}
	}()
	var start request
	select {
	case start = <-in:
	case <-ctx.Done():
		return
	}
	b, err := hex.DecodeString(start.Hash)
	if start.Kind != "login" || start.ID <= 0 || err != nil || len(b) != 16 {
		emit(event{Kind: "fail", Text: "Проверьте API ID и API hash"})
		return
	}
	opt := telegram.Options{NoUpdates: true, Device: telegram.DeviceConfig{DeviceModel: "Android", SystemVersion: "Android", AppVersion: "DimoGram 0.4.2"}}
	var ch <-chan struct{}
	if start.Text == "" {
		ch = access.Options(&opt)
	}
	client := telegram.NewClient(start.ID, start.Hash, opt)
	err = client.Run(ctx, func(ctx context.Context) error {
		err := access.Login(ctx, client, start.Text, ch, func(k, s string) (string, error) {
			emit(event{Kind: k, Text: s})
			select {
			case q := <-in:
				if q.Kind != k {
					return "", fmt.Errorf("login")
				}
				return q.Text, nil
			case <-ctx.Done():
				return "", ctx.Err()
			}
		}, func(q *qr.Code, until time.Time) {
			e := event{Kind: "qr", Until: until.Unix()}
			for y := 0; y < q.Size; y++ {
				var row strings.Builder
				for x := 0; x < q.Size; x++ {
					if q.Black(x, y) {
						row.WriteByte('1')
					} else {
						row.WriteByte('0')
					}
				}
				e.Items = append(e.Items, row.String())
			}
			emit(e)
		})
		if err != nil {
			return err
		}
		a := client.API()
		defer func() {
			c, cancel := context.WithTimeout(context.Background(), 3*time.Second)
			defer cancel()
			_, _ = a.AuthLogOut(c)
		}()
		var m mobileSession
		m.selected = -1
		q := request{Kind: "list"}
		for {
			c, cancel := context.WithTimeout(ctx, 120*time.Second)
			out, e := m.run(c, a, q)
			cancel()
			if e != nil {
				out = event{Kind: "error", Text: problem(e)}
			}
			emit(out)
			select {
			case q = <-in:
			case <-ctx.Done():
				return ctx.Err()
			}
		}
	})
	if err != nil && ctx.Err() == nil {
		emit(event{Kind: "fail", Text: problem(err)})
	}
}

type mobileSession struct {
	photos    []attachment
	chats     []chat
	selected  int
	picks     []pick
	pickType  string
	files     []attachment
	refs      []messageRef
	reactions reactionPanel
}

func (m *mobileSession) run(ctx context.Context, a *tg.Client, q request) (event, error) {
	invalid := fmt.Errorf("selection")
	var out event
	var e error
	switch q.Kind {
	case "link":
		v, msg, err := resolvePublic(ctx, a, q.Text)
		if err != nil || v.peer == nil {
			return event{Kind: "info", Text: msg}, err
		}
		m.chats = append(m.chats, v)
		q.Kind = "read"
		q.Index = len(m.chats) - 1
	case "list":
		list, e := dialogs(ctx, a)
		if e != nil {
			return out, e
		}
		m.chats = list
		m.selected = -1
		out.Kind = "list"
		for _, c := range list {
			out.Items = append(out.Items, c.name+"\n"+c.last)
		}
		return out, nil
	case "gifts":
		out.Kind = "info"
		out.Text, e = gifts(ctx, a)
		return out, e
	case "stickers", "custom", "status", "fav":
		m.picks, e = choices(ctx, a, q.Kind)
		m.pickType = q.Kind
		out.Kind = "pick"
		for _, p := range m.picks {
			out.Items = append(out.Items, p.label)
		}
		return out, e
	case "clearStatus", "statusPick":
		var st tg.EmojiStatusClass = &tg.EmojiStatusEmpty{}
		if q.Kind == "statusPick" {
			if m.pickType != "status" || q.Index < 0 || q.Index >= len(m.picks) {
				return out, invalid
			}
			st = &tg.EmojiStatus{DocumentID: m.picks[q.Index].doc.ID}
		}
		ok, err := a.AccountUpdateEmojiStatus(ctx, st)
		if !ok && err == nil {
			err = invalid
		}
		return event{Kind: "info", Text: "Статус обновлён"}, err
	}
	idx := m.selected
	if q.Kind == "read" {
		idx = q.Index
	}
	if idx < 0 || idx >= len(m.chats) {
		return out, invalid
	}
	dest := m.chats[idx]
	switch q.Kind {
	case "read":
	case "send", "file", "round":
		var id int64
		if e = binary.Read(rand.Reader, binary.LittleEndian, &id); e != nil {
			return out, e
		}
		if q.Kind == "file" || q.Kind == "round" {
			if filepath.Base(q.Text) != q.Text || !strings.HasPrefix(q.Text, "upload-") {
				return out, invalid
			}
			fi, err := os.Lstat(q.Text)
			if err != nil || !fi.Mode().IsRegular() || fi.Size() > 64<<20 {
				return out, invalid
			}
			defer os.Remove(q.Text)
			if q.Kind == "round" {
				side, sec := q.Index%1000, q.Index/1000
				if side < 1 || side > 640 || sec < 1 || sec > 60 {
					return out, invalid
				}
				e = uploadSized(ctx, a, dest.peer, q.Text, id, q.Kind, sec, side)
			} else {
				e = upload(ctx, a, dest.peer, q.Text, id, "file", 0)
			}
		} else {
			_, e = a.MessagesSendMessage(ctx, &tg.MessagesSendMessageRequest{Peer: dest.peer, Message: q.Text, RandomID: id})
		}
	case "pick":
		if q.Index < 0 || q.Index >= len(m.picks) || m.pickType == "status" {
			return out, invalid
		}
		k := "stickerSend"
		if m.pickType == "custom" {
			k = "emojiSend"
		}
		e = sendPick(ctx, a, dest, k, m.picks[q.Index])
	case "reactions":
		if q.Index < 0 || q.Index >= len(m.refs) {
			return out, invalid
		}
		m.reactions, e = panel(ctx, a, dest, m.refs[q.Index].id, idx, m.refs)
		out.Kind = "react"
		for _, v := range m.reactions.items {
			out.Items = append(out.Items, v.title)
			out.Data = append(out.Data, v.code)
		}
		if len(m.reactions.mine) > 0 {
			out.Items = append(out.Items, "Убрать реакцию")
			out.Data = append(out.Data, "clear")
		}
		return out, e
	case "react":
		if m.reactions.chat != idx || m.reactions.msg == 0 {
			return out, invalid
		}
		r, err := m.reactions.next(q.Text)
		if err != nil {
			return out, err
		}
		req := &tg.MessagesSendReactionRequest{Peer: dest.peer, MsgID: m.reactions.msg}
		req.SetReaction(r)
		_, e = a.MessagesSendReaction(ctx, req)
	case "about", "join", "leave":
		out.Kind = "info"
		out.Text, e = details(ctx, a, dest, q.Kind)
		return out, e
	case "album":
		m.photos, e = album(ctx, a, dest)
		out.Kind = "album"
		for _, p := range m.photos {
			out.Items = append(out.Items, p.label)
		}
		return out, e
	case "open", "photoPlay":
		items := m.files
		if q.Kind == "photoPlay" {
			items = m.photos
		}
		if q.Index < 0 || q.Index >= len(items) {
			return out, invalid
		}
		f := items[q.Index]
		path := "received.dat"
		os.Remove(path)
		e = save(ctx, a, f, path)
		return event{Kind: "received", Text: f.kind}, e
	default:
		return out, invalid
	}
	if e != nil {
		return out, e
	}
	var files []attachment
	var refs []messageRef
	_, e = history(ctx, a, dest, &files, &refs)
	if e != nil && q.Kind != "read" {
		return event{Kind: "info", Text: "Отправлено. Обновите историю."}, nil
	}
	if e != nil {
		return out, e
	}
	m.selected = idx
	m.files = files
	m.refs = refs
	out.Channel = dest.channel
	out.Kind = "history"
	out.IDs = []int{idx}
	out.Text = dest.name
	for _, r := range refs {
		out.Items = append(out.Items, r.name+"  "+r.date+"\n"+r.text)
	}
	for _, f := range files {
		out.Data = append(out.Data, f.label)
	}
	return out, nil
}
