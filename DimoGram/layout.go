package main

import (
	"unsafe"
)

func fit() {
	var outer, inside, area [4]int32
	call("GetWindowRect", h, uintptr(unsafe.Pointer(&outer[0])))
	call("GetClientRect", h, uintptr(unsafe.Pointer(&inside[0])))
	if call("SystemParametersInfoW", 48, 0, uintptr(unsafe.Pointer(&area[0])), 0) == 0 {
		return
	}
	w, hg := outer[2]-outer[0], outer[3]-outer[1]
	aw, ah := area[2]-area[0], area[3]-area[1]
	if aw >= w && ah >= hg {
		return
	}
	cw, ch := inside[2], inside[3]
	nw, nh := cw+min(aw-w, 0), ch+min(ah-hg, 0)
	if nw <= 0 || nh <= 0 {
		return
	}
	for i := 101; i <= 131; i++ {
		var r [4]int32
		ctrl := item(i)
		if ctrl == 0 {
			continue
		}
		call("GetWindowRect", ctrl, uintptr(unsafe.Pointer(&r[0])))
		call("MapWindowPoints", 0, h, uintptr(unsafe.Pointer(&r[0])), 2)
		call("MoveWindow", ctrl, uintptr(r[0]*nw/cw), uintptr(r[1]*nh/ch), uintptr((r[2]-r[0])*nw/cw), uintptr((r[3]-r[1])*nh/ch), 0)
	}
	call("MoveWindow", h, uintptr(area[0]+max(0, (aw-w)/2)), uintptr(area[1]+max(0, (ah-hg)/2)), uintptr(min(w, aw)), uintptr(min(hg, ah)), 1)
}
