#include <setjmp.h>
#include <stdlib.h>
#include <string.h>

#include "zport.h"
#include "tecoc.h"
#include "defext.h"
#include "deferr.h"
#include "dscren.h"
#include "libtecoc.h"
#include "libtecoc_int.h"

#define TECOC_OUTPUT_BUFSIZ 1024

struct tecoc_runtime_state {
	charptr AraBeg;
	charptr AraEnd;
	charptr ArgPtr;
	charptr CBfBeg;
	charptr CBfEnd;
	charptr CBfPtr;
	char CmdMod;
	DEFAULT CrType;
	charptr CStBeg;
	charptr CStEnd;
	DEFAULT CurInp;
	DEFAULT CurOut;
	charptr DBfBeg;
	charptr DBfPtr;
	charptr EBfBeg;
	charptr EBfEnd;
	charptr EBPtr1;
	charptr EBPtr2;
	WORD EdFlag;
	WORD EhFlag;
	charptr EndSAr;
	char ErrTxt[6];
	WORD EsFlag;
	WORD EStBot;
	struct EStck EStack[EXS_SIZE];
	WORD EStTop;
	WORD EtFlag;
	WORD EuFlag;
	WORD EvFlag;
	WORD EzFlag;
	charptr FBfBeg;
	charptr FBfEnd;
	charptr FBfPtr;
	LONG FFPage;
	charptr GapBeg;
	charptr GapEnd;
	BOOLEAN GotCtC;
	charptr IBfEnd;
	int IniSrM;
	BOOLEAN IsEofI[NIFDBS];
	BOOLEAN IsOpnI[NIFDBS];
	BOOLEAN IsOpnO[NOFDBS];
	WORD LStBot;
	struct LStck LStack[LPS_SIZE];
	WORD LstErr;
	WORD LStTop;
	LONG MArgmt;
	BOOLEAN Matchd;
	struct MStck MStack[MCS_SIZE];
	WORD MStTop;
	LONG NArgmt;
	QRptr QR;
	struct QReg QRgstr[72];
	struct QReg QStack[QRS_SIZE];
	WORD QStTop;
	DEFAULT Radix;
	LONG RefLen;
	charptr RhtSid;
	charptr SBfBeg;
	charptr SBfEnd;
	charptr SBfPtr;
	LONG SIncrm;
	WORD SMFlag;
	WORD SrcTyp;
	charptr SStPtr;
	BOOLEAN TraceM;
#if VIDEO
	DEFAULT HldFlg;
	DEFAULT HtSize;
	DEFAULT MrkFlg;
	DEFAULT ScroLn;
	DEFAULT SeeAll;
	DEFAULT TopDot;
	DEFAULT VtSize;
#if CURSES
	DEFAULT SpcMrk;
	DEFAULT KeyPad;
#endif
#endif
	struct tecoc_backend_state backend;
};

struct tecoc_session {
	struct tecoc_runtime_state state;
	int initialized;
};

static jmp_buf TecocJumpBuf;
static int TecocJumpActive = FALSE;
static DEFAULT TecocAbortStatus = EXIT_SUCCESS;
static char TecocOutput[TECOC_OUTPUT_BUFSIZ];
static size_t TecocOutputLen = 0;
static size_t TecocOutputTotal = 0;
static char *TecocUserOutput = NULL;
static size_t TecocUserOutputCap = 0;
static size_t TecocUserOutputLen = 0;

extern DEFAULT tecoc_backend_abort(DEFAULT tstat);
extern void tecoc_backend_append_output(charptr buffer, SIZE_T length);

static void tecoc_output_reset(void)
{
	TecocOutput[0] = '\0';
	TecocOutputLen = 0;
	TecocOutputTotal = 0;
	TecocUserOutput = NULL;
	TecocUserOutputCap = 0;
	TecocUserOutputLen = 0;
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

static ptrdiff_t tecoc_runtime_text_length(void)
{
	return (GapBeg - EBfBeg) + (EBfEnd - GapEnd);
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

static void tecoc_prepare_output_capture(outbuf, outbuflen)
char *outbuf;
int outbuflen;
{
	tecoc_output_reset();
	if (outbuflen > 0) {
		outbuf[0] = '\0';
		TecocUserOutput = outbuf;
		TecocUserOutputCap = (size_t)outbuflen;
	}
}

static void tecoc_release_local_qregs()
{
	QRptr qreg;
	int i;

	while (MStTop >= 0) {
		if (MStack[MStTop].QRgstr != NULL) {
			for (qreg = MStack[MStTop].QRgstr, i = 0; i < 36;
			     ++i, ++qreg) {
				if (qreg->Start != NULL) {
					ZFree((voidptr)qreg->Start);
				}
			}
			ZFree((voidptr)MStack[MStTop].QRgstr);
			MStack[MStTop].QRgstr = NULL;
		}
		--MStTop;
	}
}

static void tecoc_discard_transient_state()
{
	int i;

	tecoc_release_local_qregs();
	for (i = EQFL; i < NIFDBS; ++i) {
		ZIClos(i);
	}
	ZOClDe(EPRCFL);
	CmdMod = '\0';
	CStBeg = CBfBeg;
	CBfPtr = CBfBeg;
	if (CBfBeg != NULL) {
		CStEnd = CBfBeg - 1;
	} else {
		CStEnd = NULL;
	}
	EStBot = 0;
	EStTop = 0;
	LStBot = 0;
	LStTop = 0;
	QR = NULL;
}

static void tecoc_backend_output_done(result, status, teco_error,
	abort_status, text_length, truncated, outbuflen)
struct tecoc_result *result;
int status;
int teco_error;
int abort_status;
int text_length;
int truncated;
int outbuflen;
{
	if (result == NULL) {
		return;
	}
	result->status = status;
	result->teco_error = teco_error;
	result->abort_status = abort_status;
	result->text_length = text_length;
	result->text_truncated = truncated;
	result->output_length = (int)TecocOutputTotal;
	if (outbuflen <= 0) {
		result->output_truncated = (TecocOutputTotal > TecocOutputLen);
	} else {
		result->output_truncated =
			(TecocOutputTotal > TecocUserOutputLen);
	}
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

static DEFAULT tecoc_load_buffer(text, text_len)
const char *text;
ptrdiff_t text_len;
{
	if (text_len <= 0) {
		GapBeg = EBfBeg;
		GapEnd = EBfEnd;
		RefLen = 0;
		FFPage = 0;
		return SUCCESS;
	}
	if (tecoc_prepare_initial_text(text_len) == FAILURE) {
		return FAILURE;
	}
	MEMMOVE(GapEnd + 1, (charptr)text, (SIZE_T)text_len);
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

static void tecoc_runtime_clear()
{
	int i;

	AraBeg = NULL;
	AraEnd = NULL;
	ArgPtr = NULL;
	CBfBeg = NULL;
	CBfEnd = NULL;
	CBfPtr = NULL;
	CmdMod = '\0';
	CrType = UNTERM;
	CStBeg = NULL;
	CStEnd = NULL;
	CurInp = PINPFL;
	CurOut = POUTFL;
	DBfBeg = NULL;
	DBfPtr = NULL;
	EBfBeg = NULL;
	EBfEnd = NULL;
	EBPtr1 = NULL;
	EBPtr2 = NULL;
	EdFlag = 0;
	EhFlag = 0;
	EndSAr = NULL;
	memset(ErrTxt, 0, sizeof(((struct tecoc_runtime_state *)0)->ErrTxt));
	EsFlag = 0;
	EStBot = 0;
	memset(EStack, 0, sizeof(((struct tecoc_runtime_state *)0)->EStack));
	EStTop = 0;
	EtFlag = 0;
	EuFlag = EU_NONE;
	EvFlag = 0;
	EzFlag = 0;
	FBfBeg = NULL;
	FBfEnd = NULL;
	FBfPtr = NULL;
	FFPage = 0;
	GapBeg = NULL;
	GapEnd = NULL;
	GotCtC = FALSE;
	IBfEnd = NULL;
	IniSrM = NONE;
	for (i = 0; i < NIFDBS; ++i) {
		IsEofI[i] = FALSE;
		IsOpnI[i] = FALSE;
	}
	for (i = 0; i < NOFDBS; ++i) {
		IsOpnO[i] = FALSE;
	}
	LStBot = 0;
	memset(LStack, 0, sizeof(((struct tecoc_runtime_state *)0)->LStack));
	LstErr = ERR_XXX;
	LStTop = 0;
	MArgmt = 0;
	Matchd = FALSE;
	memset(MStack, 0, sizeof(((struct tecoc_runtime_state *)0)->MStack));
	MStTop = -1;
	NArgmt = 0;
	QR = NULL;
	memset(QRgstr, 0, sizeof(((struct tecoc_runtime_state *)0)->QRgstr));
	memset(QStack, 0, sizeof(((struct tecoc_runtime_state *)0)->QStack));
	QStTop = -1;
	Radix = 10;
	RefLen = 0;
	RhtSid = NULL;
	SBfBeg = NULL;
	SBfEnd = NULL;
	SBfPtr = NULL;
	SIncrm = 0;
	SMFlag = 0;
	SrcTyp = 0;
	SStPtr = NULL;
	TraceM = FALSE;
#if VIDEO
	HldFlg = 0;
	HtSize = 0;
	MrkFlg = 0;
	ScroLn = 0;
	SeeAll = 0;
	TopDot = 0;
	VtSize = 0;
#if CURSES
	SpcMrk = 0;
	KeyPad = 0;
#endif
#endif
	TecocAbortHandler = NULL;
	tecoc_backend_state_reset();
}

static void tecoc_runtime_save(state)
struct tecoc_runtime_state *state;
{
	state->AraBeg = AraBeg;
	state->AraEnd = AraEnd;
	state->ArgPtr = ArgPtr;
	state->CBfBeg = CBfBeg;
	state->CBfEnd = CBfEnd;
	state->CBfPtr = CBfPtr;
	state->CmdMod = CmdMod;
	state->CrType = CrType;
	state->CStBeg = CStBeg;
	state->CStEnd = CStEnd;
	state->CurInp = CurInp;
	state->CurOut = CurOut;
	state->DBfBeg = DBfBeg;
	state->DBfPtr = DBfPtr;
	state->EBfBeg = EBfBeg;
	state->EBfEnd = EBfEnd;
	state->EBPtr1 = EBPtr1;
	state->EBPtr2 = EBPtr2;
	state->EdFlag = EdFlag;
	state->EhFlag = EhFlag;
	state->EndSAr = EndSAr;
	MEMMOVE(state->ErrTxt, ErrTxt, sizeof(state->ErrTxt));
	state->EsFlag = EsFlag;
	state->EStBot = EStBot;
	MEMMOVE(state->EStack, EStack, sizeof(state->EStack));
	state->EStTop = EStTop;
	state->EtFlag = EtFlag;
	state->EuFlag = EuFlag;
	state->EvFlag = EvFlag;
	state->EzFlag = EzFlag;
	state->FBfBeg = FBfBeg;
	state->FBfEnd = FBfEnd;
	state->FBfPtr = FBfPtr;
	state->FFPage = FFPage;
	state->GapBeg = GapBeg;
	state->GapEnd = GapEnd;
	state->GotCtC = GotCtC;
	state->IBfEnd = IBfEnd;
	state->IniSrM = IniSrM;
	MEMMOVE(state->IsEofI, IsEofI, sizeof(state->IsEofI));
	MEMMOVE(state->IsOpnI, IsOpnI, sizeof(state->IsOpnI));
	MEMMOVE(state->IsOpnO, IsOpnO, sizeof(state->IsOpnO));
	state->LStBot = LStBot;
	MEMMOVE(state->LStack, LStack, sizeof(state->LStack));
	state->LstErr = LstErr;
	state->LStTop = LStTop;
	state->MArgmt = MArgmt;
	state->Matchd = Matchd;
	MEMMOVE(state->MStack, MStack, sizeof(state->MStack));
	state->MStTop = MStTop;
	state->NArgmt = NArgmt;
	state->QR = QR;
	MEMMOVE(state->QRgstr, QRgstr, sizeof(state->QRgstr));
	MEMMOVE(state->QStack, QStack, sizeof(state->QStack));
	state->QStTop = QStTop;
	state->Radix = Radix;
	state->RefLen = RefLen;
	state->RhtSid = RhtSid;
	state->SBfBeg = SBfBeg;
	state->SBfEnd = SBfEnd;
	state->SBfPtr = SBfPtr;
	state->SIncrm = SIncrm;
	state->SMFlag = SMFlag;
	state->SrcTyp = SrcTyp;
	state->SStPtr = SStPtr;
	state->TraceM = TraceM;
#if VIDEO
	state->HldFlg = HldFlg;
	state->HtSize = HtSize;
	state->MrkFlg = MrkFlg;
	state->ScroLn = ScroLn;
	state->SeeAll = SeeAll;
	state->TopDot = TopDot;
	state->VtSize = VtSize;
#if CURSES
	state->SpcMrk = SpcMrk;
	state->KeyPad = KeyPad;
#endif
#endif
	tecoc_backend_state_save(&state->backend);
}

static void tecoc_runtime_restore(state)
const struct tecoc_runtime_state *state;
{
	AraBeg = state->AraBeg;
	AraEnd = state->AraEnd;
	ArgPtr = state->ArgPtr;
	CBfBeg = state->CBfBeg;
	CBfEnd = state->CBfEnd;
	CBfPtr = state->CBfPtr;
	CmdMod = state->CmdMod;
	CrType = state->CrType;
	CStBeg = state->CStBeg;
	CStEnd = state->CStEnd;
	CurInp = state->CurInp;
	CurOut = state->CurOut;
	DBfBeg = state->DBfBeg;
	DBfPtr = state->DBfPtr;
	EBfBeg = state->EBfBeg;
	EBfEnd = state->EBfEnd;
	EBPtr1 = state->EBPtr1;
	EBPtr2 = state->EBPtr2;
	EdFlag = state->EdFlag;
	EhFlag = state->EhFlag;
	EndSAr = state->EndSAr;
	MEMMOVE(ErrTxt, state->ErrTxt, sizeof(state->ErrTxt));
	EsFlag = state->EsFlag;
	EStBot = state->EStBot;
	MEMMOVE(EStack, state->EStack, sizeof(state->EStack));
	EStTop = state->EStTop;
	EtFlag = state->EtFlag;
	EuFlag = state->EuFlag;
	EvFlag = state->EvFlag;
	EzFlag = state->EzFlag;
	FBfBeg = state->FBfBeg;
	FBfEnd = state->FBfEnd;
	FBfPtr = state->FBfPtr;
	FFPage = state->FFPage;
	GapBeg = state->GapBeg;
	GapEnd = state->GapEnd;
	GotCtC = state->GotCtC;
	IBfEnd = state->IBfEnd;
	IniSrM = state->IniSrM;
	MEMMOVE(IsEofI, state->IsEofI, sizeof(state->IsEofI));
	MEMMOVE(IsOpnI, state->IsOpnI, sizeof(state->IsOpnI));
	MEMMOVE(IsOpnO, state->IsOpnO, sizeof(state->IsOpnO));
	LStBot = state->LStBot;
	MEMMOVE(LStack, state->LStack, sizeof(state->LStack));
	LstErr = state->LstErr;
	LStTop = state->LStTop;
	MArgmt = state->MArgmt;
	Matchd = state->Matchd;
	MEMMOVE(MStack, state->MStack, sizeof(state->MStack));
	MStTop = state->MStTop;
	NArgmt = state->NArgmt;
	QR = state->QR;
	MEMMOVE(QRgstr, state->QRgstr, sizeof(state->QRgstr));
	MEMMOVE(QStack, state->QStack, sizeof(state->QStack));
	QStTop = state->QStTop;
	Radix = state->Radix;
	RefLen = state->RefLen;
	RhtSid = state->RhtSid;
	SBfBeg = state->SBfBeg;
	SBfEnd = state->SBfEnd;
	SBfPtr = state->SBfPtr;
	SIncrm = state->SIncrm;
	SMFlag = state->SMFlag;
	SrcTyp = state->SrcTyp;
	SStPtr = state->SStPtr;
	TraceM = state->TraceM;
#if VIDEO
	HldFlg = state->HldFlg;
	HtSize = state->HtSize;
	MrkFlg = state->MrkFlg;
	ScroLn = state->ScroLn;
	SeeAll = state->SeeAll;
	TopDot = state->TopDot;
	VtSize = state->VtSize;
#if CURSES
	SpcMrk = state->SpcMrk;
	KeyPad = state->KeyPad;
#endif
#endif
	TecocAbortHandler = NULL;
	tecoc_backend_state_restore(&state->backend);
}

static char *tecoc_copy_program(program, program_len)
const char *program;
int program_len;
{
	char *program_copy;

	if (program_len <= 0) {
		return NULL;
	}
	program_copy = (char *)malloc((size_t)program_len + 1);
	if (program_copy == NULL) {
		LstErr = ERR_MEM;
		return NULL;
	}
	MEMMOVE(program_copy, (charptr)program, (SIZE_T)program_len);
	program_copy[program_len] = '\0';
	return program_copy;
}

static int tecoc_run_program(program, program_len, fileio_enabled)
const char *program;
int program_len;
BOOLEAN fileio_enabled;
{
	int exec_status;
	char *program_copy;

	exec_status = TECOC_STATUS_OK;
	program_copy = tecoc_copy_program(program, program_len);
	if ((program_len > 0) && (program_copy == NULL)) {
		return TECOC_STATUS_ERROR;
	}

	tecoc_backend_set_fileio_enabled(fileio_enabled);
	LstErr = ERR_XXX;
	TecocAbortStatus = EXIT_SUCCESS;
	TecocAbortHandler = tecoc_backend_abort;
	if (setjmp(TecocJumpBuf) == 0) {
		TecocJumpActive = TRUE;
		if (program_len > 0) {
			CStBeg = CBfPtr = (charptr)program_copy;
			CStEnd = CStBeg + program_len - 1;
			CmdMod = '\0';
			EStTop = EStBot;
			LStTop = LStBot;
			if (ExeCSt() == FAILURE) {
				exec_status = TECOC_STATUS_ERROR;
			}
		}
	} else if (TecocAbortStatus != EXIT_SUCCESS) {
		exec_status = TECOC_STATUS_ERROR;
	}
	TecocJumpActive = FALSE;
	tecoc_discard_transient_state();
	TecocAbortHandler = NULL;
	tecoc_backend_set_fileio_enabled(FALSE);
	if (program_copy != NULL) {
		free(program_copy);
	}
	return exec_status;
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
	int runtime_started;
	int final_text_length;
	int final_teco_error;
	int final_abort_status;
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

	tecoc_prepare_output_capture(outbuf, outbuflen);
	tecoc_runtime_clear();
	argv0[0] = "";
	exec_status = TECOC_STATUS_OK;
	copy_status = TECOC_STATUS_OK;
	final_text_length = (int)text_len;
	final_teco_error = ERR_XXX;
	final_abort_status = EXIT_SUCCESS;
	runtime_started = FALSE;
	TecocAbortStatus = EXIT_SUCCESS;
	TecocAbortHandler = tecoc_backend_abort;

	if (setjmp(TecocJumpBuf) == 0) {
		TecocJumpActive = TRUE;
		runtime_started = TRUE;
		Init(0, argv0);
		if (tecoc_load_buffer(txtbuf, text_len) == FAILURE) {
			exec_status = TECOC_STATUS_ERROR;
		} else {
			exec_status = tecoc_run_program(program, program_len,
				FALSE);
		}
	} else if (TecocAbortStatus != EXIT_SUCCESS) {
		exec_status = TECOC_STATUS_ERROR;
	}
	TecocJumpActive = FALSE;

	if (runtime_started) {
		final_text_length = (int)tecoc_runtime_text_length();
		copy_status = tecoc_store_buffer(txtbuf, buflen);
		final_teco_error = LstErr;
		final_abort_status = TecocAbortStatus;
		ClenUp();
	}
	TecocAbortHandler = NULL;
	tecoc_runtime_clear();
	final_status = (exec_status != TECOC_STATUS_OK) ? exec_status : copy_status;
	tecoc_backend_output_done(result, final_status, final_teco_error,
		final_abort_status, final_text_length,
		copy_status == TECOC_STATUS_BUFFER_TOO_SMALL, outbuflen);
	return final_status;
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

static int tecoc_session_bootstrap(session)
struct tecoc_session *session;
{
	int exec_status;
	char *argv0[1];

	tecoc_prepare_output_capture(NULL, 0);
	tecoc_runtime_clear();
	argv0[0] = "";
	exec_status = TECOC_STATUS_OK;
	TecocAbortStatus = EXIT_SUCCESS;
	TecocAbortHandler = tecoc_backend_abort;
	if (setjmp(TecocJumpBuf) == 0) {
		TecocJumpActive = TRUE;
		Init(0, argv0);
		if (tecoc_load_buffer("", 0) == FAILURE) {
			exec_status = TECOC_STATUS_ERROR;
		}
	} else if (TecocAbortStatus != EXIT_SUCCESS) {
		exec_status = TECOC_STATUS_ERROR;
	}
	TecocJumpActive = FALSE;
	if (exec_status != TECOC_STATUS_OK) {
		ClenUp();
		TecocAbortHandler = NULL;
		tecoc_runtime_clear();
		return exec_status;
	}
	tecoc_discard_transient_state();
	tecoc_backend_set_fileio_enabled(TRUE);
	tecoc_runtime_save(&session->state);
	tecoc_backend_set_fileio_enabled(FALSE);
	tecoc_runtime_clear();
	TecocAbortHandler = NULL;
	session->initialized = TRUE;
	return TECOC_STATUS_OK;
}

struct tecoc_session *tecoc_session_create(void)
{
	struct tecoc_session *session;

	session = (struct tecoc_session *)malloc(sizeof(*session));
	if (session == NULL) {
		return NULL;
	}
	memset(session, 0, sizeof(*session));
	if (tecoc_session_bootstrap(session) != TECOC_STATUS_OK) {
		free(session);
		return NULL;
	}
	return session;
}

void tecoc_session_destroy(session)
struct tecoc_session *session;
{
	if ((session == NULL) || !session->initialized) {
		free(session);
		return;
	}
	tecoc_runtime_restore(&session->state);
	tecoc_backend_set_fileio_enabled(TRUE);
	ClenUp();
	tecoc_runtime_clear();
	tecoc_backend_state_dispose(&session->state.backend);
	free(session);
}

int tecoc_session_execute(session, program, program_len, outbuf, outbuflen,
	result)
struct tecoc_session *session;
const char *program;
int program_len;
char *outbuf;
int outbuflen;
struct tecoc_result *result;
{
	int exec_status;
	int final_text_length;
	int final_teco_error;
	int final_abort_status;

	tecoc_result_reset(result);
	if ((session == NULL) || !session->initialized || (program == NULL) ||
	    (program_len < 0) || ((outbuf == NULL) && (outbuflen > 0)) ||
	    (outbuflen < 0)) {
		if (result != NULL) {
			result->status = TECOC_STATUS_BAD_ARGUMENT;
		}
		return TECOC_STATUS_BAD_ARGUMENT;
	}

	tecoc_prepare_output_capture(outbuf, outbuflen);
	tecoc_runtime_restore(&session->state);
	exec_status = tecoc_run_program(program, program_len, TRUE);
	final_text_length = (int)tecoc_runtime_text_length();
	final_teco_error = LstErr;
	final_abort_status = TecocAbortStatus;
	tecoc_backend_set_fileio_enabled(TRUE);
	tecoc_runtime_save(&session->state);
	tecoc_runtime_clear();
	tecoc_backend_output_done(result, exec_status, final_teco_error,
		final_abort_status, final_text_length, FALSE, outbuflen);
	return exec_status;
}

int tecoc_session_set_text(session, text, text_len)
struct tecoc_session *session;
const char *text;
int text_len;
{
	if ((session == NULL) || !session->initialized || (text_len < 0) ||
	    ((text == NULL) && (text_len > 0))) {
		return TECOC_STATUS_BAD_ARGUMENT;
	}

	tecoc_runtime_restore(&session->state);
	if (tecoc_load_buffer(text, (ptrdiff_t)text_len) == FAILURE) {
		tecoc_runtime_save(&session->state);
		tecoc_runtime_clear();
		return TECOC_STATUS_ERROR;
	}
	EBPtr1 = NULL;
	EBPtr2 = NULL;
	AraBeg = NULL;
	AraEnd = NULL;
	EndSAr = NULL;
	RhtSid = NULL;
	SStPtr = NULL;
	Matchd = FALSE;
	tecoc_discard_transient_state();
	tecoc_backend_set_fileio_enabled(TRUE);
	tecoc_runtime_save(&session->state);
	tecoc_runtime_clear();
	return TECOC_STATUS_OK;
}

int tecoc_session_get_text(session, buf, buflen, text_length)
struct tecoc_session *session;
char *buf;
int buflen;
int *text_length;
{
	int copy_status;

	if ((session == NULL) || !session->initialized || (buflen < 0) ||
	    ((buf == NULL) && (buflen > 0))) {
		return TECOC_STATUS_BAD_ARGUMENT;
	}

	tecoc_runtime_restore(&session->state);
	if (text_length != NULL) {
		*text_length = (int)tecoc_runtime_text_length();
	}
	copy_status = TECOC_STATUS_OK;
	if ((buf != NULL) && (buflen > 0)) {
		copy_status = tecoc_store_buffer(buf, buflen);
	}
	tecoc_backend_set_fileio_enabled(TRUE);
	tecoc_runtime_save(&session->state);
	tecoc_runtime_clear();
	return copy_status;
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
