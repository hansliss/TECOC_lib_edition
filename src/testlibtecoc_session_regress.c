#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "libtecoc.h"

#define REGRESS_TEXT_BUF 256
#define REGRESS_OUT_BUF 256

static int write_file(path, text, text_len)
const char *path;
const char *text;
int text_len;
{
	FILE *fp;

	fp = fopen(path, "wb");
	if (fp == NULL) {
		return 1;
	}
	if ((text_len > 0) &&
	    (fwrite(text, 1, (size_t)text_len, fp) != (size_t)text_len)) {
		fclose(fp);
		return 1;
	}
	if (fclose(fp) != 0) {
		return 1;
	}
	return 0;
}

static int read_file(path, buf, buflen)
const char *path;
char *buf;
int buflen;
{
	FILE *fp;
	size_t nread;

	fp = fopen(path, "rb");
	if (fp == NULL) {
		return -1;
	}
	nread = fread(buf, 1, (size_t)(buflen - 1), fp);
	buf[nread] = '\0';
	fclose(fp);
	return (int)nread;
}

static int make_temp_path(prefix, pathbuf, pathbuflen)
const char *prefix;
char *pathbuf;
int pathbuflen;
{
	int fd;

	snprintf(pathbuf, (size_t)pathbuflen, "/tmp/%sXXXXXX", prefix);
	fd = mkstemp(pathbuf);
	if (fd < 0) {
		return 1;
	}
	close(fd);
	return 0;
}

static int session_dot_persists(void)
{
	struct tecoc_session *session;
	char text[REGRESS_TEXT_BUF];
	int status;
	int text_length;

	session = tecoc_session_create();
	if (session == NULL) {
		printf("FAIL %-24s create failed\n", "session_dot_persists");
		return 1;
	}
	status = tecoc_session_set_text(session, "world", 5);
	if (status == TECOC_STATUS_OK) {
		status = tecoc_session_execute(session, "Ihello\033", 7,
			NULL, 0, NULL);
	}
	if (status == TECOC_STATUS_OK) {
		status = tecoc_session_execute(session, "I!\033", 3,
			NULL, 0, NULL);
	}
	if (status == TECOC_STATUS_OK) {
		status = tecoc_session_get_text(session, text, sizeof(text),
			&text_length);
	}
	tecoc_session_destroy(session);
	if ((status != TECOC_STATUS_OK) ||
	    (strcmp(text, "hello!world") != 0) || (text_length != 11)) {
		printf("FAIL %-24s status=%d text=\"%s\" len=%d\n",
			"session_dot_persists", status, text, text_length);
		return 1;
	}
	printf("PASS %-24s\n", "session_dot_persists");
	return 0;
}

static int session_qreg_persists(void)
{
	struct tecoc_session *session;
	char text[REGRESS_TEXT_BUF];
	int status;

	session = tecoc_session_create();
	if (session == NULL) {
		printf("FAIL %-24s create failed\n", "session_qreg_persists");
		return 1;
	}
	status = tecoc_session_set_text(session, "abc", 3);
	if (status == TECOC_STATUS_OK) {
		status = tecoc_session_execute(session, "HXA", 3,
			NULL, 0, NULL);
	}
	if (status == TECOC_STATUS_OK) {
		status = tecoc_session_set_text(session, "", 0);
	}
	if (status == TECOC_STATUS_OK) {
		status = tecoc_session_execute(session, "GA", 2,
			NULL, 0, NULL);
	}
	if (status == TECOC_STATUS_OK) {
		status = tecoc_session_get_text(session, text, sizeof(text),
			NULL);
	}
	tecoc_session_destroy(session);
	if ((status != TECOC_STATUS_OK) || (strcmp(text, "abc") != 0)) {
		printf("FAIL %-24s status=%d text=\"%s\"\n",
			"session_qreg_persists", status, text);
		return 1;
	}
	printf("PASS %-24s\n", "session_qreg_persists");
	return 0;
}

static int session_input_file_persists(void)
{
	struct tecoc_session *session;
	char path[128];
	char text[REGRESS_TEXT_BUF];
	char program[256];
	int status;

	if (make_temp_path("libtecoc_in_", path, sizeof(path)) != 0) {
		printf("FAIL %-24s mkstemp failed\n",
			"session_input_file_persists");
		return 1;
	}
	if (write_file(path, "first\014second", 12) != 0) {
		unlink(path);
		printf("FAIL %-24s write failed\n",
			"session_input_file_persists");
		return 1;
	}

	session = tecoc_session_create();
	if (session == NULL) {
		unlink(path);
		printf("FAIL %-24s create failed\n",
			"session_input_file_persists");
		return 1;
	}

	status = tecoc_session_set_text(session, "", 0);
	snprintf(program, sizeof(program), "ER%s\033Y", path);
	if (status == TECOC_STATUS_OK) {
		status = tecoc_session_execute(session, program,
			(int)strlen(program), NULL, 0, NULL);
	}
	if (status == TECOC_STATUS_OK) {
		status = tecoc_session_get_text(session, text, sizeof(text),
			NULL);
	}
	if ((status == TECOC_STATUS_OK) && (strcmp(text, "first") == 0)) {
		status = tecoc_session_execute(session, "Y", 1, NULL, 0, NULL);
	}
	if (status == TECOC_STATUS_OK) {
		status = tecoc_session_get_text(session, text, sizeof(text),
			NULL);
	}

	tecoc_session_destroy(session);
	unlink(path);
	if ((status != TECOC_STATUS_OK) || (strcmp(text, "second") != 0)) {
		printf("FAIL %-24s status=%d text=\"%s\"\n",
			"session_input_file_persists", status, text);
		return 1;
	}
	printf("PASS %-24s\n", "session_input_file_persists");
	return 0;
}

static int session_output_file_persists(void)
{
	struct tecoc_session *session;
	char path[128];
	char text[REGRESS_TEXT_BUF];
	char program[256];
	int status;
	int nread;

	if (make_temp_path("libtecoc_out_", path, sizeof(path)) != 0) {
		printf("FAIL %-24s mkstemp failed\n",
			"session_output_file_persists");
		return 1;
	}
	unlink(path);

	session = tecoc_session_create();
	if (session == NULL) {
		printf("FAIL %-24s create failed\n",
			"session_output_file_persists");
		return 1;
	}
	status = tecoc_session_set_text(session, "alpha", 5);
	snprintf(program, sizeof(program), "EW%s\033", path);
	if (status == TECOC_STATUS_OK) {
		status = tecoc_session_execute(session, program,
			(int)strlen(program), NULL, 0, NULL);
	}
	if (status == TECOC_STATUS_OK) {
		status = tecoc_session_execute(session, "HPWEF", 5,
			NULL, 0, NULL);
	}
	tecoc_session_destroy(session);

	nread = read_file(path, text, sizeof(text));
	unlink(path);
	if ((status != TECOC_STATUS_OK) || (nread < 0) ||
	    (strcmp(text, "alpha") != 0)) {
		printf("FAIL %-24s status=%d text=\"%s\" nread=%d\n",
			"session_output_file_persists", status, text, nread);
		return 1;
	}
	printf("PASS %-24s\n", "session_output_file_persists");
	return 0;
}

static int session_wildcard_persists(void)
{
	struct tecoc_session *session;
	char dir_template[] = "/tmp/libtecoc_wild_XXXXXX";
	char path1[256];
	char path2[256];
	char pattern[256];
	char text[REGRESS_TEXT_BUF];
	char program[512];
	char *dirpath;
	int status;

	dirpath = mkdtemp(dir_template);
	if (dirpath == NULL) {
		printf("FAIL %-24s mkdtemp failed\n",
			"session_wildcard_persists");
		return 1;
	}
	snprintf(path1, sizeof(path1), "%s/alpha.txt", dirpath);
	snprintf(path2, sizeof(path2), "%s/beta.txt", dirpath);
	snprintf(pattern, sizeof(pattern), "%s/*.txt", dirpath);
	if ((write_file(path1, "a", 1) != 0) || (write_file(path2, "b", 1) != 0)) {
		unlink(path1);
		unlink(path2);
		rmdir(dirpath);
		printf("FAIL %-24s write failed\n",
			"session_wildcard_persists");
		return 1;
	}

	session = tecoc_session_create();
	if (session == NULL) {
		unlink(path1);
		unlink(path2);
		rmdir(dirpath);
		printf("FAIL %-24s create failed\n",
			"session_wildcard_persists");
		return 1;
	}

	status = tecoc_session_set_text(session, "", 0);
	snprintf(program, sizeof(program), "EN%s\033", pattern);
	if (status == TECOC_STATUS_OK) {
		status = tecoc_session_execute(session, program,
			(int)strlen(program), NULL, 0, NULL);
	}
	if (status == TECOC_STATUS_OK) {
		status = tecoc_session_execute(session, "EN\033G*", 5,
			NULL, 0, NULL);
	}
	if (status == TECOC_STATUS_OK) {
		status = tecoc_session_get_text(session, text, sizeof(text), NULL);
	}
	tecoc_session_destroy(session);

	unlink(path1);
	unlink(path2);
	rmdir(dirpath);

	if ((status != TECOC_STATUS_OK) ||
	    ((strcmp(text, path1) != 0) && (strcmp(text, path2) != 0))) {
		printf("FAIL %-24s status=%d text=\"%s\"\n",
			"session_wildcard_persists", status, text);
		return 1;
	}
	printf("PASS %-24s\n", "session_wildcard_persists");
	return 0;
}

int main(void)
{
	int failures;

	failures = 0;
	failures += session_dot_persists();
	failures += session_qreg_persists();
	failures += session_input_file_persists();
	failures += session_output_file_persists();
	failures += session_wildcard_persists();

	if (failures != 0) {
		printf("%d session regression test(s) failed\n", failures);
		return 1;
	}

	printf("all libtecoc session regression tests passed\n");
	return 0;
}
