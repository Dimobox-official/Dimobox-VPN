//go:build windows

// Dimobox XP adapter for sing-tun. GPL-3.0-or-later.
package tun

import (
	"encoding/binary"
	"errors"
	"golang.org/x/sys/windows"
	"golang.org/x/sys/windows/registry"
	"io"
	"runtime"
	"strings"
	"sync"
	"syscall"
)

const classID = "{4D36E972-E325-11CE-BFC1-08002BE10318}"
const rootKey = "SYSTEM\\CurrentControlSet\\Control\\"

func value(path, key string) string {
	k, e := registry.OpenKey(registry.LOCAL_MACHINE, path, registry.QUERY_VALUE)
	if e != nil {
		return ""
	}
	defer k.Close()
	s, _, _ := k.GetStringValue(key)
	return s
}
func device() (string, error) {
	path := rootKey + "Class\\" + classID
	k, e := registry.OpenKey(registry.LOCAL_MACHINE, path, registry.ENUMERATE_SUB_KEYS)
	if e != nil {
		return "", e
	}
	defer k.Close()
	names, e := k.ReadSubKeyNames(-1)
	if e != nil {
		return "", e
	}
	for _, n := range names {
		sub := path + "\\" + n
		if !strings.EqualFold(value(sub, "ComponentId"), "tap0901") {
			continue
		}
		id := value(sub, "NetCfgInstanceId")
		if _, e := windows.GUIDFromString(id); e != nil {
			continue
		}
		if strings.EqualFold(value(rootKey+"Network\\"+classID+"\\"+id+"\\Connection", "Name"), "Dimobox") {
			return "\\\\.\\Global\\" + id + ".tap", nil
		}
	}
	return "", errors.New("missing dedicated tap0901 adapter named Dimobox")
}

type NativeTun struct {
	options Options
	fd      windows.Handle
	stop    windows.Handle
	mu      sync.Mutex
	closed  bool
	pending sync.WaitGroup
}

func (t *NativeTun) io(code uint32, b []byte) (int, error) {
	if len(b) == 0 {
		return 0, nil
	}
	t.mu.Lock()
	if t.closed {
		t.mu.Unlock()
		return 0, io.ErrClosedPipe
	}
	t.pending.Add(1)
	t.mu.Unlock()
	defer t.pending.Done()
	ev, e := windows.CreateEvent(nil, 1, 0, nil)
	if e != nil {
		return 0, e
	}
	defer windows.CloseHandle(ev)
	ov := windows.Overlapped{HEvent: ev}
	runtime.LockOSThread()
	defer runtime.UnlockOSThread()
	defer runtime.KeepAlive(b)
	var n uint32
	switch code {
	case 0:
		e = windows.ReadFile(t.fd, b, &n, &ov)
	case 1:
		e = windows.WriteFile(t.fd, b, &n, &ov)
	default:
		e = windows.DeviceIoControl(t.fd, 0x220000|(code<<2), &b[0], uint32(len(b)), &b[0], uint32(len(b)), &n, &ov)
	}
	if e == windows.ERROR_IO_PENDING {
		status, waitErr := windows.WaitForMultipleObjects([]windows.Handle{ev, t.stop}, false, windows.INFINITE)
		if waitErr != nil || status != windows.WAIT_OBJECT_0 {
			windows.CancelIo(t.fd)
		}
		e = windows.GetOverlappedResult(t.fd, &ov, &n, true)
	}
	return int(n), e
}
func New(options Options) (WinTun, error) {
	if options.Name != "Dimobox" || options.AutoRoute || len(options.Inet4Address) != 1 || options.Inet4Address[0].String() != "10.245.0.2/30" || len(options.Inet6Address) > 0 {
		return nil, errors.New("use Dimobox IPv4 split configuration")
	}
	path, e := device()
	if e != nil {
		return nil, e
	}
	name, e := windows.UTF16PtrFromString(path)
	if e != nil {
		return nil, e
	}
	fd, e := windows.CreateFile(name, windows.GENERIC_READ|windows.GENERIC_WRITE, 0, nil, windows.OPEN_EXISTING, windows.FILE_ATTRIBUTE_SYSTEM|windows.FILE_FLAG_OVERLAPPED, 0)
	// NT 5.0 may publish the TAP symbolic link without the Global prefix.
	if e == windows.ERROR_FILE_NOT_FOUND || e == windows.ERROR_PATH_NOT_FOUND {
		if v, err := syscall.GetVersion(); err == nil && v&0xffff == 5 {
			local, err := windows.UTF16PtrFromString(strings.Replace(path, "\\Global\\", "\\", 1))
			if err != nil {
				return nil, err
			}
			fd, e = windows.CreateFile(local, windows.GENERIC_READ|windows.GENERIC_WRITE, 0, nil, windows.OPEN_EXISTING, windows.FILE_ATTRIBUTE_SYSTEM|windows.FILE_FLAG_OVERLAPPED, 0)
		}
	}
	if e != nil {
		return nil, e
	}
	stop, e := windows.CreateEvent(nil, 1, 0, nil)
	if e != nil {
		windows.CloseHandle(fd)
		return nil, e
	}
	t := &NativeTun{options: options, fd: fd, stop: stop}
	_, e = t.io(10, []byte{10, 245, 0, 2, 10, 245, 0, 0, 255, 255, 255, 252})
	if e == nil {
		dhcp := []byte{10, 245, 0, 2, 255, 255, 255, 252, 10, 245, 0, 1, 0, 0, 0, 0}
		binary.LittleEndian.PutUint32(dhcp[12:], 3600)
		_, e = t.io(7, dhcp)
	}
	if e != nil {
		t.Close()
		return nil, e
	}
	return t, nil
}
func (t *NativeTun) Name() (string, error) { return "Dimobox", nil }
func (t *NativeTun) Start() error          { _, e := t.io(6, []byte{1, 0, 0, 0}); return e }
func (t *NativeTun) Close() error {
	t.mu.Lock()
	if t.closed {
		t.mu.Unlock()
		return nil
	}
	t.closed = true
	t.mu.Unlock()
	windows.SetEvent(t.stop)
	t.pending.Wait()
	windows.CloseHandle(t.stop)
	return windows.CloseHandle(t.fd)
}
func (t *NativeTun) Read(p []byte) (int, error)  { return t.io(0, p) }
func (t *NativeTun) Write(p []byte) (int, error) { return t.io(1, p) }
func (t *NativeTun) ReadPacket() ([]byte, func(), error) {
	b := make([]byte, 2048)
	n, e := t.Read(b)
	return b[:n], func() {}, e
}
func (t *NativeTun) ReadFunc(f func([]byte)) error {
	b, _, e := t.ReadPacket()
	if e == nil {
		f(b)
	}
	return e
}
func (t *NativeTun) write(parts [][]byte) (int, error) {
	b := make([]byte, 0, 1600)
	for _, v := range parts {
		b = append(b, v...)
	}
	return t.Write(b)
}
func (t *NativeTun) UpdateRouteOptions(o Options) error {
	return errors.New("XP routes managed by client")
}
