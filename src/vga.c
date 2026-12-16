#include "io.h"
#include "kstdlib.h"
#include "ktypes.h"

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

/* Standard Mode 13h (320x200, 256 colors) register dump */
static const u8 mode_13h_regs[61] = {
    /* MISC */
    0x63,
    /* SEQ (5) */
    0x03, 0x01, 0x0F, 0x00, 0x0E,
    /* CRTC (25) */
    0x5F, 0x4F, 0x50, 0x82, 0x54, 0x80, 0xBF, 0x1F,
    0x00, 0x41, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x9C, 0x0E, 0x8F, 0x28, 0x40, 0x96, 0xB9, 0xA3,
    0xFF,
    /* GC (9) */
    0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x05, 0x0F, 0xFF,
    /* AC (21) */
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
    0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F,
    0x41, 0x00, 0x0F, 0x00, 0x00
};

/* Saved state so we can return cleanly to the shell */
static u8 saved_text_regs[61];
static u8 saved_font[8192];
static u8 saved_palette[256 * 3];
static u8 saved_text_screen[80 * 25 * 2];
static i32     text_state_saved = 0;

static void read_regs(u8 *regs) {
    *regs++ = inb(VGA_MISC_READ);
    for (i32 i = 0; i < 5; i++) {
		outb(VGA_SEQ_INDEX, i);
		*regs++ = inb(VGA_SEQ_DATA);
	}
    for (i32 i = 0; i < 25; i++) {
		outb(VGA_CRTC_INDEX, i);
		*regs++ = inb(VGA_CRTC_DATA);
	}
    for (i32 i = 0; i < 9; i++) {
		outb(VGA_GC_INDEX, i);
		*regs++ = inb(VGA_GC_DATA);
	}
    for (i32 i = 0; i < 21; i++){
        (void)inb(VGA_INSTAT);
        outb(VGA_AC_INDEX, i);
        *regs++ = inb(VGA_AC_READ);
    }
    (void)inb(VGA_INSTAT);
    outb(VGA_AC_INDEX, 0x20);
}

static void write_regs(const u8 *regs) {
    outb(VGA_MISC_WRITE, *regs++);
    for (i32 i = 0; i < 5; i++) {
        outb(VGA_SEQ_INDEX, i);
        outb(VGA_SEQ_DATA, *regs++);
    }

    /* Unlock CRTC registers 0-7 */
    outb(VGA_CRTC_INDEX, 0x03);
    outb(VGA_CRTC_DATA, inb(VGA_CRTC_DATA) | 0x80);
    outb(VGA_CRTC_INDEX, 0x11);
    outb(VGA_CRTC_DATA, inb(VGA_CRTC_DATA) & ~0x80);

    for (i32 i = 0; i < 25; i++) {
        u8 val = *regs++;
        if (i == 0x03) val |= 0x80;
        if (i == 0x11) val &= ~0x80;
        outb(VGA_CRTC_INDEX, i);
        outb(VGA_CRTC_DATA, val);
    }

    for (i32 i = 0; i < 9; i++) {
        outb(VGA_GC_INDEX, i);
        outb(VGA_GC_DATA, *regs++);
    }

    for (i32 i = 0; i < 21; i++) {
        (void)inb(VGA_INSTAT);
        outb(VGA_AC_INDEX, i);
        outb(VGA_AC_WRITE, *regs++);
    }
    (void)inb(VGA_INSTAT);
    outb(VGA_AC_INDEX, 0x20); /* Unblank display */
}

/* Read or write the 8KB font stored in VGA Plane 2 (mapped temporarily at 0xA0000) */
static void access_plane2_font(u8 *buf, i32 write) {
    outb(VGA_SEQ_INDEX, 2); u8 seq2 = inb(VGA_SEQ_DATA);
    outb(VGA_SEQ_INDEX, 4); u8 seq4 = inb(VGA_SEQ_DATA);
    outb(VGA_GC_INDEX, 4);  u8 gc4  = inb(VGA_GC_DATA);
    outb(VGA_GC_INDEX, 5);  u8 gc5  = inb(VGA_GC_DATA);
    outb(VGA_GC_INDEX, 6);  u8 gc6  = inb(VGA_GC_DATA);

    /* Flat addressing on Plane 2 at 0xA0000 */
    outb(VGA_SEQ_INDEX, 4); outb(VGA_SEQ_DATA, seq4 | 0x04);
    outb(VGA_GC_INDEX, 5);  outb(VGA_GC_DATA, gc5 & ~0x10);
    outb(VGA_GC_INDEX, 6);  outb(VGA_GC_DATA, 0x04);
    outb(VGA_GC_INDEX, 4);  outb(VGA_GC_DATA, 2);      /* Read Plane 2 */
    outb(VGA_SEQ_INDEX, 2); outb(VGA_SEQ_DATA, 1 << 2); /* Write Plane 2 */

    for (i32 i = 0; i < 8192; i++) {
        if (write)
			VGA_FB[i] = buf[i];
        else
			buf[i] = VGA_FB[i];
    }

    /* Restore registers */
    outb(VGA_SEQ_INDEX, 2); outb(VGA_SEQ_DATA, seq2);
    outb(VGA_SEQ_INDEX, 4); outb(VGA_SEQ_DATA, seq4);
    outb(VGA_GC_INDEX, 4);  outb(VGA_GC_DATA, gc4);
    outb(VGA_GC_INDEX, 5);  outb(VGA_GC_DATA, gc5);
    outb(VGA_GC_INDEX, 6);  outb(VGA_GC_DATA, gc6);
}

/* Define a color in the 256-color palette (r, g, b are 0..63) */
void vga_set_color(u8 index, u8 r, u8 g, u8 b) {
    outb(VGA_DAC_WRITE, index);
    outb(VGA_DAC_DATA, r & 0x3F);
    outb(VGA_DAC_DATA, g & 0x3F);
    outb(VGA_DAC_DATA, b & 0x3F);
}

void vga_enter_mode13h(void) {
    if (!text_state_saved) {
        read_regs(saved_text_regs);
        access_plane2_font(saved_font, 0);
        for (i32 i = 0; i < 256; i++) {
            outb(VGA_DAC_READ, i);
            saved_palette[i * 3 + 0] = inb(VGA_DAC_DATA);
            saved_palette[i * 3 + 1] = inb(VGA_DAC_DATA);
            saved_palette[i * 3 + 2] = inb(VGA_DAC_DATA);
        }
        text_state_saved = 1;
    }

    /* Save current shell text */
    for (i32 i = 0; i < 80 * 25 * 2; i++) {
        saved_text_screen[i] = TEXT_FB[i];
    }

    /* Switch to 320x200x256 */
    write_regs(mode_13h_regs);

    /* Clear screen to color 0 */
    for (i32 i = 0; i < 320 * 200; i++) {
        VGA_FB[i] = 0;
    }

    /* Set up some clean colors for Pong (6-bit RGB: 0..63) */
    vga_set_color(0,  0,  0,  0); /* 0 = Black (background) */
    vga_set_color(1, 63, 63, 63); /* 1 = White (ball / net) */
    vga_set_color(2,  0, 63, 20); /* 2 = Green (left paddle) */
    vga_set_color(3, 63, 15, 15); /* 3 = Red   (right paddle) */
}

void vga_exit_mode13h(void) {
    if (!text_state_saved) return;

    write_regs(saved_text_regs);
    access_plane2_font(saved_font, 1);

    for (i32 i = 0; i < 256; i++) {
        vga_set_color(i,
            saved_palette[i * 3 + 0],
            saved_palette[i * 3 + 1],
            saved_palette[i * 3 + 2]);
    }

    /* Restore previous shell text */
    for (i32 i = 0; i < 80 * 25 * 2; i++) {
        TEXT_FB[i] = saved_text_screen[i];
    }
}

void put_pixel(i32 x, i32 y, u8 color) {
    if (x >= 0 && x < 320 && y >= 0 && y < 200) {
        VGA_FB[y * 320 + x] = color;
    }
}
