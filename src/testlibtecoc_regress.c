#include <stdio.h>
#include <string.h>

#include "deferr.h"
#include "libtecoc.h"

#define REGRESS_TEXT_BUF 128
#define REGRESS_OUT_BUF 128

struct libtecoc_case {
	const char *name;
	const char *program_text;
	const char *initial_text;
	int text_buflen;
	int out_buflen;
	int expect_status;
	const char *expect_text;
	int expect_teco_error;
	int expect_text_truncated;
	int expect_output_truncated;
	const char *expect_output;
};

static char decode_caret(c)
char c;
{
	if (c == '?') {
		return '\177';
	}
	if (c == '@') {
		return '\000';
	}
	if ((c >= '@') && (c <= '_')) {
		return c - '@';
	}
	if ((c >= 'a') && (c <= 'z')) {
		return c - '`';
	}
	return c;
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
		if ((src[0] == '\\') && src[1]) {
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
		} else if ((src[0] == '^') && src[1]) {
			dst[len++] = decode_caret(src[1]);
			src += 2;
		} else {
			dst[len++] = *src++;
		}
	}
	return len;
}

static int run_case(tc)
struct libtecoc_case *tc;
{
	char program[REGRESS_TEXT_BUF];
	char textbuf[REGRESS_TEXT_BUF];
	char outbuf[REGRESS_OUT_BUF];
	struct tecoc_result result;
	int program_len;
	int status;
	int failed;

	program_len = decode_program(tc->program_text, program, REGRESS_TEXT_BUF);
	if (program_len < 0) {
		printf("FAIL %-24s decode overflow\n", tc->name);
		return 1;
	}

	memset(textbuf, 0, sizeof(textbuf));
	memset(outbuf, 0, sizeof(outbuf));
	strncpy(textbuf, tc->initial_text, (size_t)(tc->text_buflen - 1));
	textbuf[tc->text_buflen - 1] = '\0';

	status = tecoc_execute_ex(
		program,
		program_len,
		textbuf,
		tc->text_buflen,
		outbuf,
		tc->out_buflen,
		&result);

	failed = 0;
	if (status != tc->expect_status) {
		failed = 1;
	}
	if (strcmp(textbuf, tc->expect_text) != 0) {
		failed = 1;
	}
	if (result.teco_error != tc->expect_teco_error) {
		failed = 1;
	}
	if (result.text_truncated != tc->expect_text_truncated) {
		failed = 1;
	}
	if (result.output_truncated != tc->expect_output_truncated) {
		failed = 1;
	}
	if (strcmp(outbuf, tc->expect_output) != 0) {
		failed = 1;
	}

	if (failed) {
		printf("FAIL %-24s status=%d text=\"%s\" teco_error=%d"
		       " text_trunc=%d output_trunc=%d output=\"%s\"\n",
			tc->name,
			status,
			textbuf,
			result.teco_error,
			result.text_truncated,
			result.output_truncated,
			outbuf);
		return 1;
	}

	printf("PASS %-24s\n", tc->name);
	return 0;
}

int main(void)
{
	struct libtecoc_case cases[] = {
		{
			"insert_start",
			"Ihello^[",
			"world",
			REGRESS_TEXT_BUF,
			REGRESS_OUT_BUF,
			TECOC_STATUS_OK,
			"helloworld",
			ERR_XXX,
			0,
			0,
			""
		},
		{
			"insert_middle",
			"2CIxx^[",
			"abcd",
			REGRESS_TEXT_BUF,
			REGRESS_OUT_BUF,
			TECOC_STATUS_OK,
			"abxxcd",
			ERR_XXX,
			0,
			0,
			""
		},
		{
			"insert_end",
			"4CI!^[",
			"abcd",
			REGRESS_TEXT_BUF,
			REGRESS_OUT_BUF,
			TECOC_STATUS_OK,
			"abcd!",
			ERR_XXX,
			0,
			0,
			""
		},
		{
			"delete_start",
			"2D",
			"abcdef",
			REGRESS_TEXT_BUF,
			REGRESS_OUT_BUF,
			TECOC_STATUS_OK,
			"cdef",
			ERR_XXX,
			0,
			0,
			""
		},
		{
			"delete_middle",
			"2C2D",
			"abcdef",
			REGRESS_TEXT_BUF,
			REGRESS_OUT_BUF,
			TECOC_STATUS_OK,
			"abef",
			ERR_XXX,
			0,
			0,
			""
		},
		{
			"search_then_insert",
			"Sbc^[IX^[",
			"abcde",
			REGRESS_TEXT_BUF,
			REGRESS_OUT_BUF,
			TECOC_STATUS_OK,
			"abcXde",
			ERR_XXX,
			0,
			0,
			""
		},
		{
			"file_open_fails",
			"ERfoo^[",
			"abc",
			REGRESS_TEXT_BUF,
			REGRESS_OUT_BUF,
			TECOC_STATUS_ERROR,
			"abc",
			ERR_UFI,
			0,
			0,
			"?UFI   unable to open file foo for input\r\n"
		},
		{
			"text_truncation",
			"I12345^[",
			"abc",
			6,
			REGRESS_OUT_BUF,
			TECOC_STATUS_BUFFER_TOO_SMALL,
			"12345",
			ERR_XXX,
			1,
			0,
			""
		},
		{
			"output_truncation",
			"^Aabcdef^A",
			"",
			REGRESS_TEXT_BUF,
			5,
			TECOC_STATUS_OK,
			"",
			ERR_XXX,
			0,
			1,
			"abcd"
		}
	};
	char escape_buf[32];
	int i;
	int failures;

	failures = 0;
	for (i = 0; i < (int)(sizeof(cases) / sizeof(cases[0])); ++i) {
		failures += run_case(&cases[i]);
	}

	strcpy(escape_buf, "A$B$$C");
	tecoc_escapify(escape_buf, sizeof(escape_buf));
	if ((escape_buf[0] != 'A') || (escape_buf[1] != '\033') ||
	    (escape_buf[2] != 'B') || (escape_buf[3] != '\033') ||
	    (escape_buf[4] != '\033') || (escape_buf[5] != 'C')) {
		printf("FAIL %-24s buffer=\"%s\"\n", "escapify", escape_buf);
		failures++;
	} else {
		printf("PASS %-24s\n", "escapify");
	}

	tecoc_deescapify(escape_buf, sizeof(escape_buf));
	if (strcmp(escape_buf, "A$B$$C") != 0) {
		printf("FAIL %-24s buffer=\"%s\"\n", "deescapify", escape_buf);
		failures++;
	} else {
		printf("PASS %-24s\n", "deescapify");
	}

	if (failures != 0) {
		printf("%d regression test(s) failed\n", failures);
		return 1;
	}

	printf("all libtecoc regression tests passed\n");
	return 0;
}
