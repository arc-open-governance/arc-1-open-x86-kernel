#include <arc/proto.h>

void serial_init(void)
{
	outb(COM1 + 1, 0x00);
	outb(COM1 + 3, 0x80);
	outb(COM1 + 0, 0x01); /* 115200 */
	outb(COM1 + 1, 0x00);
	outb(COM1 + 3, 0x03);
	outb(COM1 + 2, 0xC7);
	outb(COM1 + 4, 0x0B);
}

void serial_putc(char c)
{
	int guard = 100000;
	while (!(inb(COM1 + 5) & 0x20) && guard--)
		;
	outb(COM1, (u8)c);
}

void serial_puts(const char *s)
{
	while (*s) {
		if (*s == '\n')
			serial_putc('\r');
		serial_putc(*s++);
	}
}

void serial_hex(u64 v)
{
	static const char hex[] = "0123456789abcdef";
	char buf[19];
	int i;

	buf[0] = '0';
	buf[1] = 'x';
	for (i = 0; i < 16; i++)
		buf[2 + i] = hex[(v >> (60 - 4 * i)) & 0xF];
	buf[18] = 0;
	serial_puts(buf);
}

void kprint(const char *s)
{
	serial_puts(s);
}

void kprint_line(const char *s)
{
	serial_puts(s);
	serial_puts("\n");
}

void kprint_hex(const char *label, u64 v)
{
	serial_puts(label);
	serial_hex(v);
	serial_puts("\n");
}
