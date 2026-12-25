package main

import (
	"context"
	"fmt"
	"github.com/gotd/td/tg"
	"net/url"
	"regexp"
	"strings"
)

var usernameRE = regexp.MustCompile("^[A-Za-z][A-Za-z0-9_]{2,31}$")
var giftRE = regexp.MustCompile("^[A-Za-z0-9_]{1,80}-[0-9]{1,16}$")

func parsePublic(s string) (string, string) {
	s = strings.TrimSpace(s)
	if strings.HasPrefix(s, "@") && usernameRE.MatchString(s[1:]) {
		return s[1:], ""
	}
	if strings.HasPrefix(s, "t.me/") {
		s = "https://" + s
	}
	u, e := url.Parse(s)
	if e != nil || u.User != nil || u.Fragment != "" {
		return "", ""
	}
	if u.Scheme == "tg" && u.Host == "resolve" && u.Path == "" && len(u.Query()) == 1 && usernameRE.MatchString(u.Query().Get("domain")) {
		return u.Query().Get("domain"), ""
	}
	if u.Scheme != "https" || (u.Host != "t.me" && u.Host != "telegram.me") {
		return "", ""
	}
	path := strings.Trim(u.Path, "/")
	if strings.HasPrefix(path, "nft/") && giftRE.MatchString(path[4:]) {
		return "", path[4:]
	}
	if usernameRE.MatchString(path) && path != "login" && path != "proxy" && path != "socks" && path != "joinchat" {
		return path, ""
	}
	return "", ""
}
func resolvePublic(ctx context.Context, a *tg.Client, s string) (chat, string, error) {
	name, g := parsePublic(s)
	if g != "" {
		r, e := a.PaymentsGetUniqueStarGift(ctx, g)
		if e != nil {
			return chat{}, "", e
		}
		if x, ok := r.Gift.(*tg.StarGiftUnique); ok {
			return chat{}, fmt.Sprintf("%s #%d\n%s\nВыпущено %d из %d", x.Title, x.Num, x.OwnerName, x.AvailabilityIssued, x.AvailabilityTotal), nil
		}
	}
	if name == "" {
		return chat{}, "Укажите @имя, ссылку t.me/имя или t.me/nft/Название-номер.", nil
	}
	r, e := a.ContactsResolveUsername(ctx, &tg.ContactsResolveUsernameRequest{Username: name})
	if e != nil {
		return chat{}, "", e
	}
	switch p := r.Peer.(type) {
	case *tg.PeerUser:
		for _, v := range r.Users {
			if u, ok := v.(*tg.User); ok && u.ID == p.UserID {
				return chat{name: "@" + name, status: statusName(u), peer: &tg.InputPeerUser{UserID: u.ID, AccessHash: u.AccessHash}}, "", nil
			}
		}
	case *tg.PeerChannel:
		for _, v := range r.Chats {
			if c, ok := v.(*tg.Channel); ok && c.ID == p.ChannelID {
				return chat{channel: true, name: c.Title, protected: c.Noforwards, peer: &tg.InputPeerChannel{ChannelID: c.ID, AccessHash: c.AccessHash}}, "", nil
			}
		}
	}
	return chat{}, "Чат недоступен.", nil
}
