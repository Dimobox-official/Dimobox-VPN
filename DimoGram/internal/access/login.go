package access

import (
	"context"
	"errors"
	"fmt"
	"github.com/gotd/td/telegram"
	"github.com/gotd/td/telegram/auth"
	"github.com/gotd/td/telegram/auth/qrlogin"
	"github.com/gotd/td/tg"
	"github.com/gotd/td/tgerr"
	"rsc.io/qr"
	"time"
)

type Prompt func(kind, text string) (string, error)
type Show func(*qr.Code, time.Time)

func Options(o *telegram.Options) qrlogin.LoggedIn {
	d := tg.NewUpdateDispatcher()
	ch := make(chan struct{}, 1)
	d.OnLoginToken(func(context.Context, tg.Entities, *tg.UpdateLoginToken) error {
		select {
		case ch <- struct{}{}:
		default:
		}
		return nil
	})
	o.NoUpdates = false
	o.UpdateHandler = d
	return ch
}
func NeedsPassword(e error) bool {
	return errors.Is(e, auth.ErrPasswordAuthNeeded) || tgerr.Is(e, "SESSION_PASSWORD_NEEDED")
}
func Login(ctx context.Context, c *telegram.Client, phone string, ch qrlogin.LoggedIn, prompt Prompt, show Show) error {
	au := c.Auth()
	var e error
	if phone == "" {
		_, e = c.QR().Auth(ctx, ch, func(ctx context.Context, t qrlogin.Token) error {
			code, err := qr.Encode(t.URL(), qr.M)
			if err != nil {
				return err
			}
			if ctx.Err() != nil {
				return ctx.Err()
			}
			show(code, t.Expires())
			return nil
		})
	} else {
		sent, err := au.SendCode(ctx, phone, auth.SendCodeOptions{})
		if err != nil {
			return err
		}
		switch s := sent.(type) {
		case *tg.AuthSentCode:
			code, err := prompt("code", "Введите код из Telegram")
			if err != nil {
				return err
			}
			_, e = au.SignIn(ctx, phone, code, s.PhoneCodeHash)
		case *tg.AuthSentCodeSuccess:
		default:
			return fmt.Errorf("unsupported login")
		}
	}
	if !NeedsPassword(e) {
		return e
	}
	text := "Введите облачный пароль Telegram"
	for {
		pwd, err := prompt("password", text)
		if err != nil {
			return err
		}
		_, e = au.Password(ctx, pwd)
		if !errors.Is(e, auth.ErrPasswordInvalid) && !tgerr.Is(e, "PASSWORD_HASH_INVALID") {
			return e
		}
		text = "Неверный облачный пароль. Попробуйте ещё раз."
	}
}
