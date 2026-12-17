#include "inline_asm.h"
#include "ktypes.h"
#include "ring_buffer.h"
#include "vga.h"

extern struct ring kbd_ring;

#define BALL_RADIUS 4

void	vga_enter_mode13h();
void	vga_exit_mode13h();
void	put_pixel(i32, i32, u8);

u8	pong_pop(struct ring *ring)
{
	cli();
	u8	value = ring->buffer[ring->read & 255];

	ring->read++;
	ring->count--;
	sti();
}

void	graphic_screen_clear()
{
	for (i32 i = 0; i < 320 * 200; i++)
		VGA_FB[i] = 0;
}

void	draw_ball(u32 x, u32 y)
{
	for (u32 i = x - BALL_RADIUS; i < x + BALL_RADIUS; i++)
		for (u32 j = y - BALL_RADIUS; j < y + BALL_RADIUS; j++)
			put_pixel(i, j, 1);
}

void	draw_rectangle(i32 x, i32 y, i32 width, i32 height, i32 color)
{
	for (i32 i = 0; i < width; i++) {
		for (i32 j = 0; j < height; i++)
			VGA_FB[y * (320 + j) + x + i] = color;
	}
}

void	move_ball(i32 oldx, i32 oldy, i32 x, i32 y)
{
	i32	xgap = oldx - x;
	i32	ygap = oldy - y;


	for (i32 i = y - BALL_RADIUS; i < y + BALL_RADIUS; i++) {
		VGA_FB[i * 320 + x - BALL_RADIUS] = 0;
		VGA_FB[i * 320 + x + BALL_RADIUS + 1] = 1;
	}

}

void	pong()
{
	i32	ball_x = 160;
	i32	ball_y = 100;
	u32	count = 0;

	vga_enter_mode13h();
	while (1) {
		if (count % 5000000 == 0) {
			move_ball(ball_x, ball_y, ball_x + 1, ball_y);
			ball_x++;
		}
		count++;
		if (ball_x == 314)
			break;
	}
	vga_exit_mode13h();
}
