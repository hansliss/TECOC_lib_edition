#include <stdio.h>
#include <string.h>

#include "libtecoc.h"

#define DEMO_TEXT_SIZE 256
#define DEMO_OUTPUT_SIZE 256

static char decode_caret(char c)
{
	if (c == '?') {
		return '\177';
	}
	if (c == '@') {
		return '\000';
	}
	if (c >= '@' && c <= '_') {
		return c - '@';
	}
	if (c >= 'a' && c <= 'z') {
		return c - '`';
	}
	return c;
}

static int decode_program(const char *src, char *dst, int dstlen)
{
	int len = 0;

	while (*src) {
		if (len >= dstlen) {
			return -1;
		}
		if (src[0] == '\\' && src[1]) {
			switch (src[1]) {
			case 'e':
			case 'E':
				dst[len++] = '\033';
				break;
			case 'n':
				dst[len++] = '\012';
				break;
			case 'r':
				dst[len++] = '\015';
				break;
			case 't':
				dst[len++] = '\011';
				break;
			case '\\':
				dst[len++] = '\\';
				break;
			default:
				dst[len++] = src[1];
				break;
			}
			src += 2;
		} else if (src[0] == '^' && src[1]) {
			dst[len++] = decode_caret(src[1]);
			src += 2;
		} else {
			dst[len++] = *src++;
		}
	}
	return len;
}

int main(int argc, char **argv)
{
	char program[DEMO_TEXT_SIZE];
	char text[DEMO_TEXT_SIZE];
	char output[DEMO_OUTPUT_SIZE];
	struct tecoc_result result;
	int program_len;
	int status;

	if (argc != 3) {
		fprintf(stderr, "usage: %s teco-program initial-text\n", argv[0]);
		return 2;
	}

	program_len = decode_program(argv[1], program, DEMO_TEXT_SIZE);
	if (program_len < 0) {
		fputs("program too long after escape decoding\n", stderr);
		return 2;
	}

	strncpy(text, argv[2], sizeof(text) - 1);
	text[sizeof(text) - 1] = '\0';

	status = tecoc_execute_ex(
		program,
		program_len,
		text,
		sizeof(text),
		output,
		sizeof(output),
		&result);

	printf("status=%d text=%s output=%s\n", status, text, output);
	printf("teco_error=%d text_length=%d output_length=%d\n",
		result.teco_error, result.text_length, result.output_length);
	return status != TECOC_STATUS_OK;
}
