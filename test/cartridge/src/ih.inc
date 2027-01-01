; SPDX-License-Identifier: BSD-3-Clause
; Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord)
;
; Reaches ih_handler in 10 cycles (MOS 6510 datasheet).  The caller supplies @spur.
        .macro IH_ENTRY
        bit iharm
        bpl @spur
        bvs @quiet
        jmp ih_handler
@quiet: inc ihcnt
        rti
        .endmacro
