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
	struct tecoc_session *session;
	struct tecoc_result result;
	char program[TEST_BUF_SIZE];
	char output[TEST_OUT_SIZE];
	char text[TEST_BUF_SIZE];
	int i;
	int program_len;
	int status;
	int text_length;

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
		fprintf(stderr, "tecoc_session_set_text failed: %s\n",
			status_name(status));
		tecoc_session_destroy(session);
		return 2;
	}

	for (i = 2; i < argc; ++i) {
		program_len = decode_program(argv[i], program, sizeof(program));
		if (program_len < 0) {
			fprintf(stderr, "program %d is too long after decoding\n",
				i - 1);
			tecoc_session_destroy(session);
			return 2;
		}
		status = tecoc_session_execute(session, program, program_len,
			output, sizeof(output), &result);
		printf("program[%d]: %s\n", i - 2, argv[i]);
		printf("status: %d (%s)\n", status, status_name(status));
		printf("result.status: %d (%s)\n",
			result.status, status_name(result.status));
		printf("result.teco_error: %d\n", result.teco_error);
		printf("result.abort_status: %d\n", result.abort_status);
		printf("result.text_length: %d\n", result.text_length);
		printf("result.text_truncated: %d\n", result.text_truncated);
		printf("result.output_length: %d\n", result.output_length);
		printf("result.output_truncated: %d\n", result.output_truncated);
		printf("output: %s\n", output);
		printf("last_output: %s\n", tecoc_last_output());
	}

	status = tecoc_session_get_text(session, text, sizeof(text), &text_length);
	printf("final_text_status: %d (%s)\n", status, status_name(status));
	printf("final_text_length: %d\n", text_length);
	printf("text: %s\n", text);

	tecoc_session_destroy(session);
	return 0;
}
