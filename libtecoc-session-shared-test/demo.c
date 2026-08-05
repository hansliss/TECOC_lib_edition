#include <stdio.h>
#include <string.h>

#include "libtecoc.h"

#define DEMO_PROGRAM_SIZE 256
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
	struct tecoc_session *session;
	struct tecoc_result result;
	char program[DEMO_PROGRAM_SIZE];
	char output[DEMO_OUTPUT_SIZE];
	char text[DEMO_TEXT_SIZE];
	int i;
	int program_len;
	int status;

	if (argc < 3) {
		fprintf(stderr,
			"usage: %s initial-text teco-program [teco-program ...]\n",
			argv[0]);
		return 2;
	}

	session = tecoc_session_create();
	if (session == NULL) {
		fputs("tecoc_session_create failed\n", stderr);
		return 2;
	}
	status = tecoc_session_set_text(session, argv[1], (int)strlen(argv[1]));
	if (status != TECOC_STATUS_OK) {
		fputs("tecoc_session_set_text failed\n", stderr);
		tecoc_session_destroy(session);
		return 2;
	}

	for (i = 2; i < argc; ++i) {
		program_len = decode_program(argv[i], program, sizeof(program));
		if (program_len < 0) {
			fprintf(stderr, "program %d too long after decoding\n", i - 1);
			tecoc_session_destroy(session);
			return 2;
		}
		status = tecoc_session_execute(session, program, program_len,
			output, sizeof(output), &result);
		printf("program[%d]: %s\n", i - 2, argv[i]);
		printf("status=%d teco_error=%d text_length=%d output=%s\n",
			status, result.teco_error, result.text_length, output);
		if (status != TECOC_STATUS_OK) {
			break;
		}
	}

	status = tecoc_session_get_text(session, text, sizeof(text), NULL);
	printf("final_text_status=%d text=%s\n", status, text);
	tecoc_session_destroy(session);
	return status != TECOC_STATUS_OK;
}
