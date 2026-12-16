#include "ktypes.h"
#include "ring_buffer.h"

extern struct ring kbd_ring;

void	pong()
{
	while (1) {
		u8	code;

		ring_pop(&kbd_ring, &code);
		if (code == 0x10)
			break ;
	}
}
