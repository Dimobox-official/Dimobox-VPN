//go:build windows

// Dimobox XP adapter for sing-tun. GPL-3.0-or-later.
package main

import (
	"encoding/binary"
	"errors"
	"golang.org/x/sys/windows"
	"golang.org/x/sys/windows/registry"
	"io"
	"net"
	"os"
	"runtime"
	"strings"
	"sync"
	"syscall"
	"unsafe"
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
func New(ip net.IP) (*NativeTun, error) {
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
	t := &NativeTun{fd: fd, stop: stop}
	_, e = t.io(10, []byte{26, ip[1], ip[2], ip[3], 26, 0, 0, 0, 255, 0, 0, 0})
	if e == nil {
		dhcp := []byte{26, ip[1], ip[2], ip[3], 255, 0, 0, 0, 26, 0, 0, 1, 0, 0, 0, 0}
		if ip.Equal(net.IPv4(26, 0, 0, 1)) {
			dhcp[11] = 2
		}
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
func main() {
	if len(os.Args) == 3 && os.Args[1] == "commit" {
		name := os.Args[2]
		dir := os.Getenv("APPDATA")
		if dir == "" || !strings.HasPrefix(name, "rad") || !strings.HasSuffix(name, ".tmp") || len(name) < 8 || len(name) > 30 {
			os.Exit(2)
		}
		for _, c := range name[3 : len(name)-4] {
			if c < '0' || c > '9' {
				os.Exit(2)
			}
		}
		dir += "\\Dimobox\\OpenRad\\"
		from, e := windows.UTF16PtrFromString(dir + name)
		if e != nil {
			os.Exit(2)
		}
		to, e := windows.UTF16PtrFromString(dir + "identity.bin")
		if e != nil {
			os.Exit(2)
		}
		if windows.MoveFileEx(from, to, windows.MOVEFILE_REPLACE_EXISTING|windows.MOVEFILE_WRITE_THROUGH) != nil {
			os.Exit(4)
		}
		return
	}
	if len(os.Args) != 2 {
		os.Exit(2)
	}
	if os.Args[1] == "seal" || os.Args[1] == "open" {
		b, e := io.ReadAll(io.LimitReader(os.Stdin, 65537))
		if e != nil || len(b) == 0 || len(b) > 65536 {
			os.Exit(3)
		}
		in := windows.DataBlob{Size: uint32(len(b)), Data: &b[0]}
		var out windows.DataBlob
		if os.Args[1] == "seal" {
			description, _ := windows.UTF16PtrFromString("Dimobox OpenRad")
			e = windows.CryptProtectData(&in, description, nil, 0, nil, 1, &out)
		} else {
			e = windows.CryptUnprotectData(&in, nil, nil, 0, nil, 1, &out)
		}
		if e != nil {
			os.Exit(4)
		}
		os.Stdout.Write(unsafe.Slice(out.Data, int(out.Size)))
		windows.LocalFree(windows.Handle(uintptr(unsafe.Pointer(out.Data))))
		return
	}
	ip := net.ParseIP(os.Args[1]).To4()
	if len(ip) != 4 || ip[0] != 26 || ip.Equal(net.IPv4(26, 0, 0, 0)) || ip.Equal(net.IPv4(26, 255, 255, 255)) {
		os.Exit(2)
	}
	t, e := New(ip)
	if e != nil {
		os.Exit(5)
	}
	defer t.Close()
	if t.Start() != nil {
		os.Exit(6)
	}
	os.Stdout.Write([]byte{0, 0})
	go func() {
		b := make([]byte, 2048)
		for {
			n, e := t.io(0, b[2:])
			if e != nil {
				os.Exit(7)
			}
			if n < 20 || n > 1500 || b[2]>>4 != 4 || !net.IP(b[14:18]).Equal(ip) {
				continue
			}
			binary.BigEndian.PutUint16(b, uint16(n))
			if _, e = os.Stdout.Write(b[:n+2]); e != nil {
				os.Exit(8)
			}
		}
	}()
	var header [2]byte
	for {
		if _, e := io.ReadFull(os.Stdin, header[:]); e != nil {
			return
		}
		n := binary.BigEndian.Uint16(header[:])
		if n < 20 || n > 1500 {
			return
		}
		packet := make([]byte, n)
		if _, e := io.ReadFull(os.Stdin, packet); e != nil {
			return
		}
		if packet[0]>>4 != 4 || packet[12] != 26 || binary.BigEndian.Uint16(packet[2:]) != n {
			continue
		}
		if _, e = t.io(1, packet); e != nil {
			return
		}
	}
}
