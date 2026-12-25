package main

import (
	"context"
	"fmt"
	"strings"
	"syscall"
	"unsafe"
)

func child(ctx context.Context, exe, dir string, args ...string) error {
	var si syscall.StartupInfo
	si.Cb = uint32(unsafe.Sizeof(si))
	si.Flags = 1
	si.ShowWindow = 0
	var pi syscall.ProcessInformation
	cmd := []string{syscall.EscapeArg(exe)}
	for _, a := range args {
		cmd = append(cmd, syscall.EscapeArg(a))
	}
	if ctx == nil {
		si.Flags = 0
	}
	e := syscall.CreateProcess(ptr(exe), ptr(strings.Join(cmd, " ")), nil, nil, false, 0x08000000, nil, ptr(dir), &si, &pi)
	if e != nil {
		return e
	}
	syscall.CloseHandle(pi.Thread)
	defer syscall.CloseHandle(pi.Process)
	if ctx == nil {
		return nil
	}
	for {
		rc, e := syscall.WaitForSingleObject(pi.Process, 100)
		if e != nil {
			return e
		}
		if rc == 0 {
			var code uint32
			if e = syscall.GetExitCodeProcess(pi.Process, &code); e != nil {
				return e
			}
			if code != 0 {
				return fmt.Errorf("media process %d", code)
			}
			return nil
		}
		if ctx.Err() != nil {
			syscall.TerminateProcess(pi.Process, 1)
			syscall.WaitForSingleObject(pi.Process, 1500)
			return ctx.Err()
		}
	}
}
