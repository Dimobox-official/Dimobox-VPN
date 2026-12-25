package access

import (
	"context"
	"errors"
	"fmt"
	"github.com/gotd/td/telegram"
	"github.com/gotd/td/telegram/auth"
	"github.com/gotd/td/tg"
	"github.com/gotd/td/tgerr"
	"testing"
)

func TestLogin(t *testing.T) {
	if !NeedsPassword(auth.ErrPasswordAuthNeeded) || !NeedsPassword(fmt.Errorf("QR: %w", tgerr.New(401, "SESSION_PASSWORD_NEEDED"))) || NeedsPassword(errors.New("other")) || NeedsPassword(nil) {
		t.Fatal("password detection")
	}
	o := telegram.Options{NoUpdates: true}
	ch := Options(&o)
	if o.NoUpdates {
		t.Fatal("updates off")
	}
	if err := o.UpdateHandler.Handle(context.Background(), &tg.UpdateShort{Update: &tg.UpdateLoginToken{}}); err != nil {
		t.Fatal(err)
	}
	select {
	case <-ch:
	default:
		t.Fatal("lost early token")
	}
}
