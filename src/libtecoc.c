#include <setjmp.h>
#include <stdlib.h>
#include <string.h>

#include "zport.h"
#include "tecoc.h"
#include "defext.h"
#include "deferr.h"
#include "libtecoc.h"

#define TECOC_OUTPUT_BUFSIZ 1024

static jmp_buf TecocJumpBuf;
static int TecocJumpActive = FALSE;
static DEFAULT TecocAbortStatus = EXIT_SUCCESS;
static char TecocOutput[TECOC_OUTPUT_BUFSIZ];
static size_t TecocOutputLen = 0;
static size_t TecocOutputTotal = 0;
static char *TecocUserOutput = NULL;
static size_t TecocUserOutputCap = 0;
static size_t TecocUserOutputLen = 0;

static void tecoc_output_reset(void)
{
	TecocOutput[0] = '\0';
	TecocOutputLen = 0;
	TecocOutputTotal = 0;
	TecocUserOutput = NULL;
	TecocUserOutputCap = 0;
	TecocUserOutputLen = 0;
}

static ptrdiff_t tecoc_input_length(txtbuf, buflen)
const char *txtbuf;
int buflen;
{
	ptrdiff_t len;

	for (len = 0; len < (ptrdiff_t)buflen; ++len) {
		if (txtbuf[len] == '\0') {
			return len;
		}
	}
	return -1;
}

static DEFAULT tecoc_prepare_initial_text(text_len)
ptrdiff_t text_len;
{
	SIZE_T cur_eb_size;
	SIZE_T new_eb_size;
	SIZE_T new_total_size;
	charptr new_beg;

	cur_eb_size = (EBfEnd - EBfBeg) + 1;
	if ((SIZE_T)text_len <= cur_eb_size) {
		GapBeg = EBfBeg;
		GapEnd = EBfEnd - text_len;
		return SUCCESS;
	}

	new_eb_size = (SIZE_T)text_len + (SIZE_T)EBFEXP;
	new_total_size = new_eb_size + (SIZE_T)IBFINIT;
	new_beg = (charptr)ZRaloc(EBfBeg, new_total_size);
	if (new_beg == NULL) {
		LstErr = ERR_MEM;
		return FAILURE;
	}

	EBfBeg = new_beg;
	EBfEnd = EBfBeg + new_eb_size - 1;
	IBfEnd = EBfEnd + IBFINIT;
	GapBeg = EBfBeg;
	GapEnd = EBfEnd - text_len;
	return SUCCESS;
}

static void tecoc_append_capture(buffer, length, target, cap, used)
charptr buffer;
SIZE_T length;
char *target;
size_t cap;
size_t *used;
{
	size_t copy_len;

	if ((length <= 0) || (target == NULL) || (cap == 0)) {
		return;
	}
	if (*used >= (cap - 1)) {
		return;
	}
	copy_len = (size_t)length;
	if (copy_len > (cap - 1) - *used) {
		copy_len = (cap - 1) - *used;
	}
	MEMMOVE(target + *used, buffer, copy_len);
	*used += copy_len;
	target[*used] = '\0';
}

static void tecoc_result_reset(result)
struct tecoc_result *result;
{
	if (result == NULL) {
		return;
	}
	result->status = TECOC_STATUS_OK;
	result->teco_error = ERR_XXX;
	result->abort_status = EXIT_SUCCESS;
	result->text_length = 0;
	result->text_truncated = FALSE;
	result->output_length = 0;
	result->output_truncated = FALSE;
}

void tecoc_backend_append_output(buffer, length)
charptr buffer;
SIZE_T length;
{
	TecocOutputTotal += (size_t)length;
	tecoc_append_capture(
		buffer,
		length,
		TecocOutput,
		(size_t)TECOC_OUTPUT_BUFSIZ,
		&TecocOutputLen);
	tecoc_append_capture(
		buffer,
		length,
		TecocUserOutput,
		TecocUserOutputCap,
		&TecocUserOutputLen);
}

DEFAULT tecoc_backend_abort(tstat)
DEFAULT tstat;
{
	TecocAbortStatus = tstat;
	if (TecocJumpActive) {
		longjmp(TecocJumpBuf, 1);
	}
	return FALSE;
}

static DEFAULT tecoc_load_buffer(txtbuf, text_len)
const char *txtbuf;
ptrdiff_t text_len;
{
	if (text_len <= 0) {
		GapBeg = EBfBeg;
		GapEnd = EBfEnd;
		return SUCCESS;
	}
	if (tecoc_prepare_initial_text(text_len) == FAILURE) {
		return FAILURE;
	}
	MEMMOVE(GapEnd + 1, (charptr)txtbuf, (SIZE_T)text_len);
	RefLen = -text_len;
	FFPage = 0;
	return SUCCESS;
}

static int tecoc_store_buffer(txtbuf, buflen)
char *txtbuf;
int buflen;
{
	ptrdiff_t left_len;
	ptrdiff_t right_len;
	ptrdiff_t total_len;
	ptrdiff_t copy_len;
	ptrdiff_t first_chunk;

	if (buflen <= 0) {
		return TECOC_STATUS_BAD_ARGUMENT;
	}

	left_len = GapBeg - EBfBeg;
	right_len = EBfEnd - GapEnd;
	total_len = left_len + right_len;
	copy_len = total_len;
	if (copy_len > (ptrdiff_t)(buflen - 1)) {
		copy_len = buflen - 1;
	}
	first_chunk = left_len;
	if (first_chunk > copy_len) {
		first_chunk = copy_len;
	}
	if (first_chunk > 0) {
		MEMMOVE(txtbuf, EBfBeg, (SIZE_T)first_chunk);
	}
	if (copy_len > first_chunk) {
		MEMMOVE(txtbuf + first_chunk, GapEnd + 1,
			(SIZE_T)(copy_len - first_chunk));
	}
	txtbuf[copy_len] = '\0';
	return (total_len > (ptrdiff_t)(buflen - 1)) ?
		TECOC_STATUS_BUFFER_TOO_SMALL : TECOC_STATUS_OK;
}

int tecoc_execute_ex(program, program_len, txtbuf, buflen, outbuf, outbuflen,
	result)
const char *program;
int program_len;
char *txtbuf;
int buflen;
char *outbuf;
int outbuflen;
struct tecoc_result *result;
{
	int exec_status;
	int copy_status;
	int final_status;
	int session_ready;
	int final_text_length;
	char *program_copy;
	ptrdiff_t text_len;
	char *argv0[1];

	tecoc_result_reset(result);
	if ((program == NULL) || (txtbuf == NULL) || (buflen <= 0) ||
	    (program_len < 0) || ((outbuf == NULL) && (outbuflen > 0)) ||
	    (outbuflen < 0)) {
		if (result != NULL) {
			result->status = TECOC_STATUS_BAD_ARGUMENT;
		}
		return TECOC_STATUS_BAD_ARGUMENT;
	}
	text_len = tecoc_input_length(txtbuf, buflen);
	if (text_len < 0) {
		if (result != NULL) {
			result->status = TECOC_STATUS_BAD_ARGUMENT;
		}
		return TECOC_STATUS_BAD_ARGUMENT;
	}

	tecoc_output_reset();
	if (outbuflen > 0) {
		outbuf[0] = '\0';
		TecocUserOutput = outbuf;
		TecocUserOutputCap = (size_t)outbuflen;
	}
	TecocAbortStatus = EXIT_SUCCESS;
	TecocAbortHandler = tecoc_backend_abort;
	LstErr = ERR_XXX;
	argv0[0] = "";
	exec_status = TECOC_STATUS_OK;
	session_ready = FALSE;
	final_text_length = (int)text_len;
	program_copy = NULL;

	if (program_len > 0) {
		program_copy = (char *)malloc((size_t)program_len + 1);
		if (program_copy == NULL) {
			TecocAbortHandler = NULL;
			if (result != NULL) {
				result->status = TECOC_STATUS_ERROR;
				result->teco_error = ERR_MEM;
			}
			return TECOC_STATUS_ERROR;
		}
		MEMMOVE(program_copy, (charptr)program, (SIZE_T)program_len);
		program_copy[program_len] = '\0';
	}

	if (setjmp(TecocJumpBuf) == 0) {
		TecocJumpActive = TRUE;
		Init(0, argv0);
		session_ready = TRUE;
		if (tecoc_load_buffer(txtbuf, text_len) == FAILURE) {
			exec_status = TECOC_STATUS_ERROR;
		}
		if (program_len > 0) {
			CStBeg = CBfPtr = (charptr)program_copy;
			CStEnd = CStBeg + program_len - 1;
			CmdMod = '\0';
			EStTop = EStBot;
			LStTop = LStBot;
			MStTop = -1;
			if ((exec_status == TECOC_STATUS_OK) && (ExeCSt() == FAILURE)) {
				exec_status = TECOC_STATUS_ERROR;
			}
		}
	} else if (TecocAbortStatus != EXIT_SUCCESS) {
		exec_status = TECOC_STATUS_ERROR;
	}

	TecocJumpActive = FALSE;
	copy_status = TECOC_STATUS_OK;
	if (session_ready) {
		final_text_length = (int)((GapBeg - EBfBeg) + (EBfEnd - GapEnd));
		copy_status = tecoc_store_buffer(txtbuf, buflen);
	}
	final_status = (exec_status != TECOC_STATUS_OK) ? exec_status : copy_status;
	ClenUp();
	TecocAbortHandler = NULL;
	if (program_copy != NULL) {
		free(program_copy);
	}

	if (result != NULL) {
		result->status = final_status;
		result->teco_error = LstErr;
		result->abort_status = TecocAbortStatus;
		result->text_length = final_text_length;
		result->text_truncated =
			(copy_status == TECOC_STATUS_BUFFER_TOO_SMALL);
		result->output_length = (int)TecocOutputTotal;
		if (outbuflen <= 0) {
			result->output_truncated =
				(TecocOutputTotal > TecocOutputLen);
		} else {
			result->output_truncated =
				(TecocOutputTotal > TecocUserOutputLen);
		}
	}

	if (exec_status != TECOC_STATUS_OK) {
		return exec_status;
	}
	return copy_status;
}

int tecoc_execute(program, txtbuf, buflen)
const char *program;
char *txtbuf;
int buflen;
{
	return tecoc_execute_ex(
		program,
		(int)strlen(program),
		txtbuf,
		buflen,
		NULL,
		0,
		NULL);
}

const char *tecoc_last_output(void)
{
	return TecocOutput;
}

void tecoc_escapify(buf, buflen)
char *buf;
int buflen;
{
	int i;

	if ((buf == NULL) || (buflen <= 0)) {
		return;
	}
	for (i = 0; i < buflen; ++i) {
		if (buf[i] == '\0') {
			return;
		}
		if (buf[i] == '$') {
			buf[i] = '\033';
		}
	}
}

void tecoc_deescapify(buf, buflen)
char *buf;
int buflen;
{
	int i;

	if ((buf == NULL) || (buflen <= 0)) {
		return;
	}
	for (i = 0; i < buflen; ++i) {
		if (buf[i] == '\0') {
			return;
		}
		if (buf[i] == '\033') {
			buf[i] = '$';
		}
	}
}
