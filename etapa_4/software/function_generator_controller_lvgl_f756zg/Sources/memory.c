#include <stddef.h>
#include <stdint.h>

// funcoes minimas usadas sem a biblioteca padrao
// o gcc em -Os/-O3 troca lacos do lvgl por chamadas a memmove e strlen,
// por isso elas tambem ficam aqui. este arquivo e compilado com
// -fno-tree-loop-distribute-patterns para nao virar recursao.

void *memcpy(void *destination, const void *source, size_t count)
{
	uint8_t *dst = destination;
	const uint8_t *src = source;

	while (count-- > 0U)
	{
		*dst++ = *src++;
	}

	return destination;
}

void *memmove(void *destination, const void *source, size_t count)
{
	uint8_t *dst = destination;
	const uint8_t *src = source;

	if ((dst == src) || (count == 0U))
	{
		return destination;
	}

	if (dst < src)
	{
		while (count-- > 0U)
		{
			*dst++ = *src++;
		}
	}
	else
	{
		dst += count;
		src += count;
		while (count-- > 0U)
		{
			*--dst = *--src;
		}
	}

	return destination;
}

void *memset(void *destination, int value, size_t count)
{
	uint8_t *dst = destination;

	while (count-- > 0U)
	{
		*dst++ = (uint8_t)value;
	}

	return destination;
}

int memcmp(const void *left, const void *right, size_t count)
{
	const uint8_t *a = left;
	const uint8_t *b = right;

	while (count-- > 0U)
	{
		if (*a != *b)
		{
			return (int)*a - (int)*b;
		}
		a++;
		b++;
	}

	return 0;
}

size_t strlen(const char *text)
{
	const char *end = text;

	while (*end != '\0')
	{
		end++;
	}

	return (size_t)(end - text);
}
