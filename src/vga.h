#ifndef VGA_H
#define VGA_H

/* VGA I/O Ports */
#define VGA_AC_INDEX   0x3C0
#define VGA_AC_WRITE   0x3C0
#define VGA_AC_READ    0x3C1
#define VGA_MISC_WRITE 0x3C2
#define VGA_SEQ_INDEX  0x3C4
#define VGA_SEQ_DATA   0x3C5
#define VGA_DAC_READ   0x3C7
#define VGA_DAC_WRITE  0x3C8
#define VGA_DAC_DATA   0x3C9
#define VGA_MISC_READ  0x3CC
#define VGA_GC_INDEX   0x3CE
#define VGA_GC_DATA    0x3CF
#define VGA_CRTC_INDEX 0x3D4
#define VGA_CRTC_DATA  0x3D5
#define VGA_INSTAT     0x3DA

#define VGA_FB   ((volatile u8 *)0xA0000)
#define TEXT_FB  ((volatile u8 *)0xB8000)

#endif
