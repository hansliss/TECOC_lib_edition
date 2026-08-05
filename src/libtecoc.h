#ifndef LIBTECOC_H
#define LIBTECOC_H

#define TECOC_STATUS_OK 0
#define TECOC_STATUS_ERROR 1
#define TECOC_STATUS_BUFFER_TOO_SMALL 2
#define TECOC_STATUS_BAD_ARGUMENT 3

struct tecoc_result {
	int status;
	int teco_error;
	int abort_status;
	int text_length;
	int text_truncated;
	int output_length;
	int output_truncated;
};

struct tecoc_session;

int tecoc_execute(const char *program, char *txtbuf, int buflen);
int tecoc_execute_ex(
	const char *program,
	int program_len,
	char *txtbuf,
	int buflen,
	char *outbuf,
	int outbuflen,
	struct tecoc_result *result);
struct tecoc_session *tecoc_session_create(void);
void tecoc_session_destroy(struct tecoc_session *session);
int tecoc_session_execute(
	struct tecoc_session *session,
	const char *program,
	int program_len,
	char *outbuf,
	int outbuflen,
	struct tecoc_result *result);
int tecoc_session_set_text(
	struct tecoc_session *session,
	const char *text,
	int text_len);
int tecoc_session_get_text(
	struct tecoc_session *session,
	char *buf,
	int buflen,
	int *text_length);
const char *tecoc_last_output(void);
void tecoc_escapify(char *buf, int buflen);
void tecoc_deescapify(char *buf, int buflen);

#endif
