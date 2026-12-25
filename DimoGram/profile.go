package main

import (
	"context"
	"fmt"
	"github.com/gotd/td/tg"
	"strings"
	"time"
)

func userTitle(u *tg.User) string {
	name := strings.TrimSpace(u.FirstName + " " + u.LastName)
	if u.Username != "" {
		name += " @" + u.Username
	}
	if u.Bot {
		name += " • бот"
	}
	if u.Premium {
		name += " ★"
	}
	return name
}
func people(s *strings.Builder, ids []int64, users []tg.UserClass) {
	names := map[int64]string{}
	for _, v := range users {
		if u, ok := v.(*tg.User); ok {
			names[u.ID] = userTitle(u)
		}
	}
	count := 0
	for _, id := range ids {
		if name := names[id]; name != "" {
			fmt.Fprintf(s, "\n%s", name)
			count++
		}
		if count == 100 {
			break
		}
	}
	if count == 0 {
		s.WriteString("\nСписок недоступен.")
	}
}
func details(ctx context.Context, a *tg.Client, c chat, action string) (string, error) {
	var s strings.Builder
	fmt.Fprintf(&s, "%s\n", c.name)
	switch p := c.peer.(type) {
	case *tg.InputPeerUser:
		r, e := a.UsersGetFullUser(ctx, &tg.InputUser{UserID: p.UserID, AccessHash: p.AccessHash})
		if e != nil {
			return "", e
		}
		s.WriteString(r.FullUser.About)
		if len(r.FullUser.BotInfo.Commands) > 0 {
			s.WriteString("\n\nКоманды бота")
		}
		for _, cmd := range r.FullUser.BotInfo.Commands {
			fmt.Fprintf(&s, "\n/%s — %s", cmd.Command, cmd.Description)
		}
	case *tg.InputPeerChat:
		r, e := a.MessagesGetFullChat(ctx, p.ChatID)
		if e != nil {
			return "", e
		}
		if f, ok := r.FullChat.(*tg.ChatFull); ok {
			s.WriteString(f.About)
			if part, ok := f.Participants.(*tg.ChatParticipants); ok {
				fmt.Fprintf(&s, "\nУчастники • %d", len(part.Participants))
				var ids []int64
				for _, v := range part.Participants {
					ids = append(ids, v.GetUserID())
				}
				people(&s, ids, r.Users)
			} else {
				s.WriteString("\nСписок участников недоступен.")
			}
		}
	case *tg.InputPeerChannel:
		peer := &tg.InputChannel{ChannelID: p.ChannelID, AccessHash: p.AccessHash}
		if action == "join" {
			_, e := a.ChannelsJoinChannel(ctx, peer)
			return "Вступление подтверждено Telegram. Обновите список чатов.", e
		}
		if action == "leave" {
			_, e := a.ChannelsLeaveChannel(ctx, peer)
			return "Вы вышли. Обновите список чатов.", e
		}
		r, e := a.ChannelsGetFullChannel(ctx, peer)
		if e != nil {
			return "", e
		}
		label := "Участники"
		for _, v := range r.Chats {
			if g, ok := v.(*tg.Channel); ok && g.ID == p.ChannelID {
				if g.Broadcast {
					label = "Подписчики"
				}
				if g.Username != "" {
					fmt.Fprintf(&s, "@%s\n", g.Username)
				}
				if g.Left {
					s.WriteString("Вы не состоите в этом чате\n")
				}
			}
		}
		if f, ok := r.FullChat.(*tg.ChannelFull); ok {
			s.WriteString(f.About)
			if n, ok := f.GetParticipantsCount(); ok {
				fmt.Fprintf(&s, "\n%s • %d", label, n)
			}
			if !f.CanViewParticipants || f.ParticipantsHidden {
				s.WriteString("\nСписок скрыт или недоступен.")
				return s.String(), nil
			}
			part, err := a.ChannelsGetParticipants(ctx, &tg.ChannelsGetParticipantsRequest{Channel: peer, Filter: &tg.ChannelParticipantsRecent{}, Limit: 100})
			if v, ok := part.(*tg.ChannelsChannelParticipants); err == nil && ok {
				var ids []int64
				for _, x := range v.Participants {
					if u, ok := x.(interface{ GetUserID() int64 }); ok {
						ids = append(ids, u.GetUserID())
					}
				}
				people(&s, ids, v.Users)
			} else {
				s.WriteString("\nСписок недоступен.")
			}
		}
	}
	return s.String(), nil
}
func photoItem(p *tg.Photo) attachment {
	best := ""
	width := 0
	kind := "image"
	label := "Фото"
	for _, v := range p.Sizes {
		switch t := v.(type) {
		case *tg.PhotoSize:
			if t.W > width {
				best = t.Type
				width = t.W
			}
		case *tg.PhotoSizeProgressive:
			if t.W > width {
				best = t.Type
				width = t.W
			}
		}
	}
	width = 0
	for _, v := range p.VideoSizes {
		if t, ok := v.(*tg.VideoSize); ok && t.W > width && t.Size > 0 && t.Size <= 16<<20 {
			kind = "video"
			label = "Видео"
			best = t.Type
			width = t.W
		}
	}
	if best == "" {
		return attachment{}
	}
	return attachment{kind: kind, label: label + " • " + time.Unix(int64(p.Date), 0).Format("02.01.2006"), loc: &tg.InputPhotoFileLocation{ID: p.ID, AccessHash: p.AccessHash, FileReference: p.FileReference, ThumbSize: best}}
}
func album(ctx context.Context, a *tg.Client, c chat) ([]attachment, error) {
	var docs []tg.PhotoClass
	if p, ok := c.peer.(*tg.InputPeerUser); ok {
		r, e := a.PhotosGetUserPhotos(ctx, &tg.PhotosGetUserPhotosRequest{UserID: &tg.InputUser{UserID: p.UserID, AccessHash: p.AccessHash}, Limit: 30})
		if e != nil {
			return nil, e
		}
		docs = r.GetPhotos()
	} else if !c.protected {
		r, e := a.MessagesSearch(ctx, &tg.MessagesSearchRequest{Peer: c.peer, Filter: &tg.InputMessagesFilterChatPhotos{}, Limit: 30})
		if e != nil {
			return nil, e
		}
		if m, ok := r.AsModified(); ok {
			for _, v := range m.GetMessages() {
				if msg, ok := v.(*tg.MessageService); ok {
					if x, ok := msg.Action.(*tg.MessageActionChatEditPhoto); ok {
						docs = append(docs, x.Photo)
					}
				}
			}
		}
	}
	var out []attachment
	for _, d := range docs {
		if p, ok := d.(*tg.Photo); ok {
			if x := photoItem(p); x.loc != nil {
				out = append(out, x)
			}
		}
	}
	return out, nil
}
