#include "inline_asm.h"
#include "ktypes.h"
#include "ring_buffer.h"
#include "vga.h"

extern struct ring kbd_ring;

#define RAD 4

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
	for (u32 i = x - RAD; i < x + RAD; i++)
		for (u32 j = y - RAD; j < y + RAD; j++)
			put_pixel(i, j, 1);
}

void	draw_rectangle(i32 x, i32 y, i32 width, i32 height, i32 color)
{
	for (i32 i = 0; i < width; i++) {
		for (i32 j = 0; j < height; j++)
			VGA_FB[(y + j) * (320) + x + i] = color;
	}
}


//make sure the x and y step don't overlap to gain vga writes
void	move_ball(i32 oldx, i32 oldy, i32 x, i32 y)
{
	i32	dx = oldx - x;
	i32	dy = oldy - y;

	if (dx < 0) {
		//going right
		draw_rectangle(oldx - RAD, oldy - RAD, -dx, RAD * 2, 0);
		draw_rectangle(oldx + RAD, y - RAD, -dx, RAD * 2, 1);
	} else if (dx > 0){
		//going left
		draw_rectangle(oldx + RAD - dx, oldy - RAD, dx, RAD * 2, 0);
		draw_rectangle(x - RAD, y - RAD, dx, RAD * 2, 1);
	}
	if (dy < 0) {
		//going down
		draw_rectangle(oldx - RAD, oldy - RAD, RAD * 2, -dy, 0);
		draw_rectangle(x - RAD, y + RAD + dy, RAD * 2, -dy, 1);
	} else {
		//going up
		draw_rectangle(oldx - RAD, oldy + RAD - dy, RAD * 2, dy, 0);
		draw_rectangle(x - RAD, y - RAD, RAD * 2, dy, 1);
	}
}

void	test_direction(i32 x_step, i32 y_step)
{
	i32	ball_x = 160;
	i32	ball_y = 100;
	u32	count = 0;

	draw_rectangle(ball_x - RAD, ball_y - RAD, RAD * 2, RAD * 2, 1);
	while (1) {
		if (count % 2500000 == 0) {
			i32	oldx = ball_x;
			i32	oldy = ball_y;

			ball_y += y_step;
			ball_x += x_step;
			move_ball(oldx, oldy, ball_x, ball_y);
		}
		count++;
		if (ball_y <= 5 || ball_y >= 195 || ball_x <= 5 || ball_x >= 315)
			break;
	}
}

void	pong()
{
	vga_enter_mode13h();

	test_direction(1, 0);

	test_direction(2, 1);
	test_direction(1, 1);
	test_direction(1, 2);

	test_direction(0, 1);

	test_direction(-1, 2);
	test_direction(-1, 1);
	test_direction(-2, 1);

	test_direction(-1, 0);

	test_direction(-2, -1);
	test_direction(-1, -1);
	test_direction(-1, -2);

	test_direction(0, -1);

	test_direction(1, -2);
	test_direction(1, -1);
	test_direction(2, -1);

	vga_exit_mode13h();
}
