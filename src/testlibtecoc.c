#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "libtecoc.h"

#define TEST_BUF_SIZE 8192
#define TEST_OUT_SIZE 4096

static const char *status_name(int status)
{
	switch (status) {
	    case TECOC_STATUS_OK:
		return "TECOC_STATUS_OK";
	    case TECOC_STATUS_ERROR:
		return "TECOC_STATUS_ERROR";
	    case TECOC_STATUS_BUFFER_TOO_SMALL:
		return "TECOC_STATUS_BUFFER_TOO_SMALL";
	    case TECOC_STATUS_BAD_ARGUMENT:
		return "TECOC_STATUS_BAD_ARGUMENT";
	    default:
		return "TECOC_STATUS_UNKNOWN";
	}
}

static char decode_escape(c)
char c;
{
	switch (c) {
	    case 'e':
	    case 'E':
		return '\033';
	    case 'n':
		return '\012';
	    case 'r':
		return '\015';
	    case 't':
		return '\011';
	    case '\\':
		return '\\';
	    case '0':
		return '\0';
	    default:
		return c;
	}
}

static int decode_program(src, dst, dstlen)
const char *src;
char *dst;
int dstlen;
{
	int len;

	len = 0;
	while (*src) {
		if (len >= dstlen) {
			return -1;
		}
		if ((src[0] == '^') && (src[1] == '[')) {
			dst[len++] = '\033';
			src += 2;
		} else if ((src[0] == '\\') && src[1]) {
			dst[len++] = decode_escape(src[1]);
			src += 2;
		} else {
			dst[len++] = *src++;
		}
	}
	return len;
}

int main(argc, argv)
int argc;
char **argv;
{
	char program[TEST_BUF_SIZE];
	int program_len;
	int status;
	char *buffer;
	char output[TEST_OUT_SIZE];
	struct tecoc_result result;

	if (argc != 3) {
		fprintf(stderr, "usage: %s teco-program initial-text\n", argv[0]);
		return 2;
	}

	program_len = decode_program(argv[1], program, TEST_BUF_SIZE);
	if (program_len < 0) {
		fputs("program too long after escape decoding\n", stderr);
		return 2;
	}

	buffer = (char *)malloc(TEST_BUF_SIZE);
	if (buffer == NULL) {
		fputs("malloc failed\n", stderr);
		return 2;
	}

	strncpy(buffer, argv[2], TEST_BUF_SIZE - 1);
	buffer[TEST_BUF_SIZE - 1] = '\0';

	status = tecoc_execute_ex(
		program,
		program_len,
		buffer,
		TEST_BUF_SIZE,
		output,
		TEST_OUT_SIZE,
		&result);

	printf("status: %d (%s)\n", status, status_name(status));
	printf("result.status: %d (%s)\n",
		result.status, status_name(result.status));
	printf("result.teco_error: %d\n", result.teco_error);
	printf("result.abort_status: %d\n", result.abort_status);
	printf("result.text_length: %d\n", result.text_length);
	printf("result.text_truncated: %d\n", result.text_truncated);
	printf("result.output_length: %d\n", result.output_length);
	printf("result.output_truncated: %d\n", result.output_truncated);
	printf("text: %s\n", buffer);
	printf("output: %s\n", output);
	printf("last_output: %s\n", tecoc_last_output());

	free(buffer);
	return (status == TECOC_STATUS_OK) ? 0 : 1;
}
