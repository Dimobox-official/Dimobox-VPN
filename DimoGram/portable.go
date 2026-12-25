package main

import (
	"context"
	"crypto/rand"
	"encoding/binary"
	"fmt"
	"github.com/gotd/td/telegram/downloader"
	"github.com/gotd/td/telegram/uploader"
	"github.com/gotd/td/tg"
	"github.com/gotd/td/tgerr"
	"os"
	"path/filepath"
	"strings"
	"time"
	"unicode/utf16"
)

type chat struct {
	channel   bool
	last      string
	emoji     int64
	photo     int64
	status    string
	protected bool
	name      string
	peer      tg.InputPeerClass
}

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
			if u.Bot {
				name += " • бот"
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
			title := g.Title + " • группа"
			if g.Broadcast {
				title = g.Title + " • канал"
			}
			c := chat{channel: true, name: title, peer: &tg.InputPeerChannel{ChannelID: g.ID, AccessHash: g.AccessHash}, protected: g.Noforwards}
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
			giftLabel := ""
			switch svc.Action.(type) {
			case *tg.MessageActionGiftPremium, *tg.MessageActionGiftCode:
				giftLabel = "Подарок Telegram Premium"
			case *tg.MessageActionStarGift, *tg.MessageActionStarGiftUnique, *tg.MessageActionGiftStars:
				giftLabel = "Подарок Telegram"
			}
			if giftLabel != "" {
				stamp := time.Unix(int64(svc.Date), 0).Format("02.01 15:04")
				*refs = append(*refs, messageRef{id: svc.ID, name: "Telegram", date: stamp, text: giftLabel, label: giftLabel, offset: len(utf16.Encode([]rune(b.String())))})
				fmt.Fprintf(&b, "[%s] %s\r\n", giftLabel, stamp)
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

type attachment struct {
	kind  string
	label string
	loc   tg.InputFileLocationClass
}

var available []attachment

func describe(m *tg.Message) attachment {
	var x attachment
	switch v := m.Media.(type) {
	case *tg.MessageMediaPhoto:
		x.kind = "image"
		x.label = "Фото"
		if p, ok := v.Photo.(*tg.Photo); ok && !m.Noforwards && v.TTLSeconds == 0 {
			size := ""
			max := 0
			for _, s := range p.Sizes {
				switch t := s.(type) {
				case *tg.PhotoSize:
					if t.W > max {
						size = t.Type
						max = t.W
					}
				case *tg.PhotoSizeProgressive:
					if t.W > max {
						size = t.Type
						max = t.W
					}
				}
			}
			if size != "" {
				x.loc = &tg.InputPhotoFileLocation{ID: p.ID, AccessHash: p.AccessHash, FileReference: p.FileReference, ThumbSize: size}
			}
		}
	case *tg.MessageMediaDocument:
		x.label = "Файл"
		if v.Video {
			x.label = "Видео"
		}
		if v.Round {
			x.label = "Видеосообщение"
		}
		if v.Voice {
			x.label = "Голосовое"
		}
		if d, ok := v.Document.(*tg.Document); ok {
			switch d.MimeType {
			case "application/x-tgsticker":
				x.kind = "tgs"
			case "image/jpeg", "image/png", "image/webp":
				x.kind = "image"
			case "video/mp4", "video/webm", "video/x-msvideo":
				x.kind = "video"
			case "audio/ogg", "audio/mpeg", "audio/wav", "audio/mp4", "audio/x-wav":
				x.kind = "audio"
			}
			for _, a := range d.Attributes {
				switch t := a.(type) {
				case *tg.DocumentAttributeSticker:
					x.label = "Стикер " + t.Alt
				case *tg.DocumentAttributeFilename:
					x.label += " • " + t.FileName
				}
			}
			if !m.Noforwards && v.TTLSeconds == 0 && d.Size > 0 && d.Size <= 64<<20 {
				x.loc = &tg.InputDocumentFileLocation{ID: d.ID, AccessHash: d.AccessHash, FileReference: d.FileReference}
			}
		}
	}
	return x
}
func upload(ctx context.Context, a *tg.Client, p tg.InputPeerClass, path string, n int64, k string, sec int) error {
	return uploadSized(ctx, a, p, path, n, k, sec, 240)
}
func uploadSized(ctx context.Context, a *tg.Client, p tg.InputPeerClass, path string, n int64, k string, sec, side int) error {
	f, e := uploader.NewUploader(a).FromPath(ctx, path)
	if e != nil {
		return e
	}
	var media tg.InputMediaClass = &tg.InputMediaUploadedDocument{File: f, MimeType: "application/octet-stream", ForceFile: true, Attributes: []tg.DocumentAttributeClass{&tg.DocumentAttributeFilename{FileName: filepath.Base(path)}}}
	switch strings.ToLower(filepath.Ext(path)) {
	case ".jpg", ".jpeg", ".png":
		media = &tg.InputMediaUploadedPhoto{File: f}
	}
	if k == "voice" {
		media = &tg.InputMediaUploadedDocument{File: f, MimeType: "audio/ogg", Attributes: []tg.DocumentAttributeClass{&tg.DocumentAttributeAudio{Voice: true, Duration: sec}}}
	}
	if k == "round" {
		media = &tg.InputMediaUploadedDocument{File: f, MimeType: "video/mp4", Attributes: []tg.DocumentAttributeClass{&tg.DocumentAttributeVideo{RoundMessage: true, Duration: float64(sec), W: side, H: side}}}
	}
	_, e = a.MessagesSendMedia(ctx, &tg.MessagesSendMediaRequest{Peer: p, Media: media, RandomID: n})
	return e
}
func save(ctx context.Context, a *tg.Client, x attachment, path string) error {
	f, e := os.OpenFile(path, os.O_WRONLY|os.O_CREATE|os.O_EXCL, 0600)
	if e != nil {
		return e
	}
	_, e = downloader.NewDownloader().Download(a, x.loc).Stream(ctx, f)
	err := f.Close()
	if e == nil {
		e = err
	}
	if e != nil {
		os.Remove(path)
	}
	return e
}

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

func statusName(u *tg.User) string {
	switch x := u.Status.(type) {
	case *tg.UserStatusOnline:
		if int64(x.Expires) > time.Now().Unix() {
			return "в сети"
		}
	case *tg.UserStatusOffline:
		return "был(а) " + time.Unix(int64(x.WasOnline), 0).Format("02.01 15:04")
	case *tg.UserStatusRecently:
		return "недавно"
	case *tg.UserStatusLastWeek:
		return "на этой неделе"
	case *tg.UserStatusLastMonth:
		return "в этом месяце"
	}
	return ""
}
