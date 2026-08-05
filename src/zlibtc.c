#include <errno.h>
#include <glob.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "zport.h"
#include "tecoc.h"
#include "defext.h"
#include "deferr.h"
#include "dchars.h"
#include "dscren.h"
#include "libtecoc_int.h"

extern DEFAULT tecoc_backend_abort(DEFAULT tstat);
extern void tecoc_backend_append_output(charptr buffer, SIZE_T length);

static char TecocEgIni[FILENAME_MAX];
static char TecocEgLib[FILENAME_MAX];
static char TecocEgMem[FILENAME_MAX];
static char TecocEgVte[FILENAME_MAX];
static FILE *TecocIFiles[NIFDBS];
static int TecocIFisCR[NIFDBS];
static struct tecoc_backend_ofile TecocOFiles[NOFDBS];
static BOOLEAN TecocFileIOEnabled = FALSE;
static char **TecocWildPaths = NULL;
static int TecocWildCount = 0;
static int TecocWildIndex = 0;

static char *tecoc_eg_slot(what)
DEFAULT what;
{
	switch (what) {
	    case EG_INI: return TecocEgIni;
	    case EG_LIB: return TecocEgLib;
	    case EG_MEM: return TecocEgMem;
	    case EG_VTE: return TecocEgVte;
	    default: return NULL;
	}
}

static VVOID ZErMsg()
{
	ErrStr(ERR_SYS, strerror(errno));
}

static int tecoc_mkstemp_path(pathbuf, pathbuflen, dirname, prefix)
char *pathbuf;
size_t pathbuflen;
char *dirname;
char *prefix;
{
	int fd;
	int need_slash;

	need_slash = (dirname[0] != '\0') &&
		(dirname[strlen(dirname) - 1] != '/');
	if (snprintf(pathbuf, pathbuflen, "%s%s%sXXXXXX",
		     dirname, need_slash ? "/" : "", prefix) >=
	    (int)pathbuflen) {
		errno = ENAMETOOLONG;
		return -1;
	}
	fd = mkstemp(pathbuf);
	return fd;
}

static void tecoc_wild_free_entries(paths, count)
char **paths;
int count;
{
	int i;

	if (paths == NULL) {
		return;
	}
	for (i = 0; i < count; ++i) {
		if (paths[i] != NULL) {
			free(paths[i]);
		}
	}
	free(paths);
}

static void tecoc_wild_reset_global()
{
	tecoc_wild_free_entries(TecocWildPaths, TecocWildCount);
	TecocWildPaths = NULL;
	TecocWildCount = 0;
	TecocWildIndex = 0;
}

static int tecoc_wild_dup_state(dst_paths, src_paths, count)
char ***dst_paths;
char **src_paths;
int count;
{
	char **new_paths;
	int i;

	*dst_paths = NULL;
	if (count <= 0) {
		return SUCCESS;
	}
	new_paths = (char **)calloc((size_t)count, sizeof(char *));
	if (new_paths == NULL) {
		return FAILURE;
	}
	for (i = 0; i < count; ++i) {
		new_paths[i] = strdup(src_paths[i]);
		if (new_paths[i] == NULL) {
			tecoc_wild_free_entries(new_paths, count);
			return FAILURE;
		}
	}
	*dst_paths = new_paths;
	return SUCCESS;
}

void tecoc_backend_state_reset(void)
{
	MEMMOVE(TecocEgIni, "", 1);
	MEMMOVE(TecocEgLib, "", 1);
	MEMMOVE(TecocEgMem, "", 1);
	MEMMOVE(TecocEgVte, "", 1);
	memset(TecocIFiles, 0, sizeof(TecocIFiles));
	memset(TecocIFisCR, 0, sizeof(TecocIFisCR));
	memset(TecocOFiles, 0, sizeof(TecocOFiles));
	TecocFileIOEnabled = FALSE;
	tecoc_wild_reset_global();
}

void tecoc_backend_state_dispose(state)
struct tecoc_backend_state *state;
{
	if (state == NULL) {
		return;
	}
	tecoc_wild_free_entries(state->wild_paths, state->wild_count);
	state->wild_paths = NULL;
	state->wild_count = 0;
	state->wild_index = 0;
}

void tecoc_backend_state_save(state)
struct tecoc_backend_state *state;
{
	if (state == NULL) {
		return;
	}
	MEMMOVE(state->eg_ini, TecocEgIni, sizeof(TecocEgIni));
	MEMMOVE(state->eg_lib, TecocEgLib, sizeof(TecocEgLib));
	MEMMOVE(state->eg_mem, TecocEgMem, sizeof(TecocEgMem));
	MEMMOVE(state->eg_vte, TecocEgVte, sizeof(TecocEgVte));
	MEMMOVE(state->ifiles, TecocIFiles, sizeof(TecocIFiles));
	MEMMOVE(state->if_is_cr, TecocIFisCR, sizeof(TecocIFisCR));
	MEMMOVE(state->ofiles, TecocOFiles, sizeof(TecocOFiles));
	state->fileio_enabled = TecocFileIOEnabled;
	tecoc_backend_state_dispose(state);
	state->wild_count = TecocWildCount;
	state->wild_index = TecocWildIndex;
	if (tecoc_wild_dup_state(&state->wild_paths, TecocWildPaths,
				 TecocWildCount) == FAILURE) {
		state->wild_count = 0;
		state->wild_index = 0;
	}
}

void tecoc_backend_state_restore(state)
const struct tecoc_backend_state *state;
{
	if (state == NULL) {
		tecoc_backend_state_reset();
		return;
	}
	MEMMOVE(TecocEgIni, state->eg_ini, sizeof(TecocEgIni));
	MEMMOVE(TecocEgLib, state->eg_lib, sizeof(TecocEgLib));
	MEMMOVE(TecocEgMem, state->eg_mem, sizeof(TecocEgMem));
	MEMMOVE(TecocEgVte, state->eg_vte, sizeof(TecocEgVte));
	MEMMOVE(TecocIFiles, state->ifiles, sizeof(TecocIFiles));
	MEMMOVE(TecocIFisCR, state->if_is_cr, sizeof(TecocIFisCR));
	MEMMOVE(TecocOFiles, state->ofiles, sizeof(TecocOFiles));
	TecocFileIOEnabled = state->fileio_enabled;
	tecoc_wild_reset_global();
	if (tecoc_wild_dup_state(&TecocWildPaths, state->wild_paths,
				 state->wild_count) == FAILURE) {
		TecocWildCount = 0;
		TecocWildIndex = 0;
	} else {
		TecocWildCount = state->wild_count;
		TecocWildIndex = state->wild_index;
	}
}

void tecoc_backend_set_fileio_enabled(enabled)
BOOLEAN enabled;
{
	TecocFileIOEnabled = enabled;
}

voidptr ZAlloc(MemSize)
SIZE_T MemSize;
{
	return malloc(MemSize);
}

VVOID ZBell(void)
{
}

DEFAULT ZChIn(NoWait)
BOOLEAN NoWait;
{
	(void)NoWait;
	return ESCAPE;
}

LONG ZClnEG(EGWhat, EGOper, TxtPtr)
DEFAULT EGWhat;
DEFAULT EGOper;
charptr TxtPtr;
{
	char *slot;

	slot = tecoc_eg_slot(EGWhat);
	if (slot == NULL) {
		return 0L;
	}
	if (EGOper == CLEAR_VAL) {
		slot[0] = '\0';
		return 0L;
	}
	if (EGOper == SET_VAL) {
		strncpy(slot, (char *)TxtPtr, FILENAME_MAX - 1);
		slot[FILENAME_MAX - 1] = '\0';
		return 0L;
	}
	if ((EGOper == GET_VAL) && (slot[0] != '\0')) {
		return (InsStr((charptr)slot, (ptrdiff_t)strlen(slot)) == FAILURE) ?
			0L : -1L;
	}
	return 0L;
}

VVOID ZClnUp(void)
{
}

#if DEBUGGING || CONSISTENCY_CHECKING
ULONG Zcp2ul(cp)
voidptr cp;
{
	return (ULONG)cp;
}
#endif

VVOID ZDoCmd(GBfBeg, GBfPtr)
charptr GBfBeg;
charptr GBfPtr;
{
	(void)GBfBeg;
	(void)GBfPtr;
	(void)tecoc_backend_abort(EXIT_SUCCESS);
}

VVOID ZDspBf(buffer, length)
charptr buffer;
SIZE_T length;
{
	tecoc_backend_append_output(buffer, length);
}

VVOID ZDspCh(Charac)
char Charac;
{
	tecoc_backend_append_output((charptr)&Charac, 1);
}

DEFAULT ZExCtB()
{
	time_t clockt;
	struct tm *time_of_day;
	int tecodate;

	clockt = time(NULL);
	time_of_day = localtime(&clockt);
	tecodate = ((time_of_day->tm_year) * 16 + time_of_day->tm_mon + 1) * 32
		+ time_of_day->tm_mday;
	return PushEx((LONG)tecodate, OPERAND);
}

DEFAULT ZExCtH()
{
	time_t clockt;
	struct tm *time_of_day;
	int tecotime;

	clockt = time(NULL);
	time_of_day = localtime(&clockt);
	tecotime = time_of_day->tm_hour * 60;
	tecotime += time_of_day->tm_min;
	tecotime *= 30;
	tecotime += time_of_day->tm_sec >> 1;
	return PushEx((LONG)tecotime, OPERAND);
}

DEFAULT ZExeEJ()
{
	if (EStTop == EStBot) {
		NArgmt = 0;
	} else {
		UMinus();
		if (GetNmA() == FAILURE) {
			return FAILURE;
		}
	}
	if (NArgmt == -1) {
		return PushEx((LONG)25858, OPERAND);
	}
	if (NArgmt == 0) {
		return PushEx((LONG)getpid(), OPERAND);
	}
	return ExeNYI();
}

VVOID ZExit(estat)
DEFAULT estat;
{
	(void)tecoc_backend_abort(estat);
}

VVOID ZFree(pointer)
voidptr pointer;
{
	free(pointer);
}

VVOID ZHelp(HlpBeg, HlpEnd, SysLib, Prompt)
charptr HlpBeg;
charptr HlpEnd;
BOOLEAN SysLib;
BOOLEAN Prompt;
{
	(void)HlpBeg;
	(void)HlpEnd;
	(void)SysLib;
	(void)Prompt;
	(void)ExeNYI();
}

VVOID ZIClos(IfIndx)
DEFAULT IfIndx;
{
	if (!IsOpnI[IfIndx]) {
		return;
	}
	if (TecocIFiles[IfIndx] != NULL) {
		if (fclose(TecocIFiles[IfIndx]) == EOF) {
			ZErMsg();
			ErrMsg(ERR_UCI);
			ZExit(EXIT_FAILURE);
		}
		TecocIFiles[IfIndx] = NULL;
	}
	IsOpnI[IfIndx] = FALSE;
	IsEofI[IfIndx] = FALSE;
	TecocIFisCR[IfIndx] = 0;
}

VVOID ZCpyBl(Destin, Source, Length)
charptr Destin;
charptr Source;
SIZE_T Length;
{
	if (Source < Destin) {
		Source += Length;
		Destin += Length;
		while (Length-- > 0) {
			*--Destin = *--Source;
		}
	} else {
		while (Length-- > 0) {
			*Destin++ = *Source++;
		}
	}
}

VVOID ZOClDe(OfIndx)
DEFAULT OfIndx;
{
	if (!IsOpnO[OfIndx]) {
		return;
	}
	if (TecocOFiles[OfIndx].ostream != NULL) {
		if (fclose(TecocOFiles[OfIndx].ostream) == EOF) {
			ZErMsg();
			ErrStr(ERR_UCO, TecocOFiles[OfIndx].ofnam);
			ZExit(EXIT_FAILURE);
		}
		TecocOFiles[OfIndx].ostream = NULL;
	}
	if (TecocOFiles[OfIndx].ofnam[0] != '\0') {
		if (remove(TecocOFiles[OfIndx].ofnam) != 0) {
			ZErMsg();
			ErrStr(ERR_UCD, TecocOFiles[OfIndx].ofnam);
			ZExit(EXIT_FAILURE);
		}
	}
	memset(&TecocOFiles[OfIndx], 0, sizeof(TecocOFiles[OfIndx]));
	IsOpnO[OfIndx] = FALSE;
}

VVOID ZOClos(OfIndx)
DEFAULT OfIndx;
{
	char tmpfsp[FILENAME_MAX];

	if (!IsOpnO[OfIndx]) {
		return;
	}
	if (TecocOFiles[OfIndx].ostream != NULL) {
		if (fclose(TecocOFiles[OfIndx].ostream) == EOF) {
			ZErMsg();
			ErrMsg(ERR_UCO);
			ZExit(EXIT_FAILURE);
		}
		TecocOFiles[OfIndx].ostream = NULL;
	}
	if (TecocOFiles[OfIndx].otnam[0] != '\0') {
		if (TecocOFiles[OfIndx].for_backup) {
			strcpy(tmpfsp, TecocOFiles[OfIndx].otnam);
			if ((EzFlag & EZ_NO_STRIP) == 0) {
				char *dotptr;

				dotptr = strchr(tmpfsp, '.');
				if (dotptr != NULL) {
					*dotptr = '\0';
				}
			}
			strcat(tmpfsp, ".bak");
			if (access(tmpfsp, 0) == 0) {
				if (remove(tmpfsp) != 0) {
					ZErMsg();
					ErrMsg(ERR_UCO);
					ZExit(EXIT_FAILURE);
				}
			}
			if (rename(TecocOFiles[OfIndx].otnam, tmpfsp) != 0) {
				ZErMsg();
				ErrMsg(ERR_UCO);
				ZExit(EXIT_FAILURE);
			}
		} else {
			if (remove(TecocOFiles[OfIndx].otnam) != 0) {
				ZErMsg();
				ErrMsg(ERR_UCO);
				ZExit(EXIT_FAILURE);
			}
		}
		if (rename(TecocOFiles[OfIndx].ofnam,
			   TecocOFiles[OfIndx].otnam) != 0) {
			ZErMsg();
			ErrMsg(ERR_UCO);
			ZExit(EXIT_FAILURE);
		}
	}
	memset(&TecocOFiles[OfIndx], 0, sizeof(TecocOFiles[OfIndx]));
	IsOpnO[OfIndx] = FALSE;
}

DEFAULT ZOpInp(IfIndx, EIFile, RepFNF)
DEFAULT IfIndx;
BOOLEAN EIFile;
BOOLEAN RepFNF;
{
	charptr dummyp;
	char TmpBfr[FILENAME_MAX];
	ptrdiff_t TmpLen;
	BOOLEAN noDot;

	if (!TecocFileIOEnabled) {
		return FAILURE;
	}
	*FBfPtr = '\0';
	TecocIFiles[IfIndx] = fopen(FBfBeg, "r");
	if (TecocIFiles[IfIndx] != NULL) {
		TecocIFisCR[IfIndx] = 0;
		IsOpnI[IfIndx] = TRUE;
		IsEofI[IfIndx] = FALSE;
		return SUCCESS;
	}
	if (EIFile) {
		TmpLen = FBfPtr - FBfBeg;
		noDot = strchr(FBfBeg, '.') == NULL;
		if (noDot) {
			strcat(FBfBeg, ".tec");
			FBfPtr += 4;
			TecocIFiles[IfIndx] = fopen(FBfBeg, "r");
			if (TecocIFiles[IfIndx] != NULL) {
				TecocIFisCR[IfIndx] = 0;
				IsOpnI[IfIndx] = TRUE;
				IsEofI[IfIndx] = FALSE;
				return SUCCESS;
			}
		}
		MEMMOVE(TmpBfr, FBfBeg, (SIZE_T)TmpLen);
		dummyp = NULL;
		if (ZClnEG(EG_LIB, GET_VAL, dummyp) == -1) {
			MEMMOVE(FBfPtr, TmpBfr, (SIZE_T)TmpLen);
			FBfPtr += TmpLen;
			*FBfPtr = '\0';
			TecocIFiles[IfIndx] = fopen(FBfBeg, "r");
			if (TecocIFiles[IfIndx] != NULL) {
				TecocIFisCR[IfIndx] = 0;
				IsOpnI[IfIndx] = TRUE;
				IsEofI[IfIndx] = FALSE;
				return SUCCESS;
			}
			if (noDot) {
				strcat(FBfBeg, ".tec");
				FBfPtr += 4;
				TecocIFiles[IfIndx] = fopen(FBfBeg, "r");
				if (TecocIFiles[IfIndx] != NULL) {
					TecocIFisCR[IfIndx] = 0;
					IsOpnI[IfIndx] = TRUE;
					IsEofI[IfIndx] = FALSE;
					return SUCCESS;
				}
			}
		}
	}
	if (!RepFNF && ((errno == ENODEV) || (errno == ENOENT))) {
		return FILENF;
	}
	ZErMsg();
	return FAILURE;
}

DEFAULT ZOpOut(OfIndx, RepErr, Backup)
DEFAULT OfIndx;
BOOLEAN RepErr;
BOOLEAN Backup;
{
	char *dirname;
	char *slash;
	struct stat bufstat;
	int temp_fd;
	int tmpflag;
	int n;

	if (!TecocFileIOEnabled) {
		return FAILURE;
	}
	*FBfPtr = '\0';
	memset(&TecocOFiles[OfIndx], 0, sizeof(TecocOFiles[OfIndx]));
	tmpflag = 0;
	temp_fd = -1;
	if (access(FBfBeg, 0) == 0) {
		tmpflag = 1;
		n = (int)(FBfPtr - FBfBeg);
		dirname = (char *)malloc((size_t)n + 4);
		if (dirname == NULL) {
			ErrMsg(ERR_MEM);
			return FAILURE;
		}
		strcpy(dirname, FBfBeg);
		slash = dirname + n;
		while ((slash > dirname) && (*slash != '/')) {
			--slash;
		}
		if ((*slash == '/') && (slash == dirname)) {
			*(slash + 1) = '\0';
		} else if (*slash == '/') {
			*slash = '\0';
		} else {
			dirname[0] = '.';
			dirname[1] = '\0';
		}
		temp_fd = tecoc_mkstemp_path(TecocOFiles[OfIndx].ofnam,
			sizeof(TecocOFiles[OfIndx].ofnam), dirname, "tecoc");
		free(dirname);
		if (temp_fd < 0) {
			ZErMsg();
			return FAILURE;
		}
		strcpy(TecocOFiles[OfIndx].otnam, FBfBeg);
		if (stat(FBfBeg, &bufstat) != 0) {
			memset(&bufstat, 0, sizeof(bufstat));
		}
	} else {
		strcpy(TecocOFiles[OfIndx].ofnam, FBfBeg);
		TecocOFiles[OfIndx].otnam[0] = '\0';
		memset(&bufstat, 0, sizeof(bufstat));
	}
	if (temp_fd >= 0) {
		TecocOFiles[OfIndx].ostream = fdopen(temp_fd, "w");
		if (TecocOFiles[OfIndx].ostream == NULL) {
			close(temp_fd);
		}
	} else {
		TecocOFiles[OfIndx].ostream = fopen(TecocOFiles[OfIndx].ofnam, "w");
	}
	if (TecocOFiles[OfIndx].ostream == NULL) {
		if (RepErr) {
			ZErMsg();
		}
		memset(&TecocOFiles[OfIndx], 0, sizeof(TecocOFiles[OfIndx]));
		return FAILURE;
	}
	if (tmpflag) {
		fchmod(fileno(TecocOFiles[OfIndx].ostream),
		       bufstat.st_mode | S_IRUSR | S_IWUSR);
	}
	TecocOFiles[OfIndx].for_backup = Backup;
	IsOpnO[OfIndx] = TRUE;
	if ((TecocOFiles[OfIndx].otnam[0] != '\0') && RepErr && !Backup) {
		ZDspBf("% Superseding existing file\r\n", 29);
	}
	return SUCCESS;
}

VVOID ZPrsCL(argc, argv)
int argc;
char **argv;
{
	(void)argc;
	(void)argv;
}

DEFAULT ZPWild()
{
	glob_t matches;
	int i;
	int keep_count;
	char **keep_paths;

	if (!TecocFileIOEnabled) {
		return FAILURE;
	}
	tecoc_wild_reset_global();
	*FBfPtr = '\0';
	memset(&matches, 0, sizeof(matches));
	if (glob(FBfBeg, GLOB_ERR | GLOB_MARK, NULL, &matches) != 0) {
		globfree(&matches);
		return FAILURE;
	}
	keep_count = 0;
	for (i = 0; i < (int)matches.gl_pathc; ++i) {
		size_t len;

		len = strlen(matches.gl_pathv[i]);
		if ((len > 0) && (matches.gl_pathv[i][len - 1] != '/')) {
			++keep_count;
		}
	}
	if (keep_count == 0) {
		globfree(&matches);
		return FAILURE;
	}
	keep_paths = (char **)calloc((size_t)keep_count, sizeof(char *));
	if (keep_paths == NULL) {
		globfree(&matches);
		ErrMsg(ERR_MEM);
		return FAILURE;
	}
	keep_count = 0;
	for (i = 0; i < (int)matches.gl_pathc; ++i) {
		size_t len;

		len = strlen(matches.gl_pathv[i]);
		if ((len > 0) && (matches.gl_pathv[i][len - 1] != '/')) {
			keep_paths[keep_count] = strdup(matches.gl_pathv[i]);
			if (keep_paths[keep_count] == NULL) {
				tecoc_wild_free_entries(keep_paths, keep_count + 1);
				globfree(&matches);
				ErrMsg(ERR_MEM);
				return FAILURE;
			}
			++keep_count;
		}
	}
	globfree(&matches);
	TecocWildPaths = keep_paths;
	TecocWildCount = keep_count;
	TecocWildIndex = 0;
	return SUCCESS;
}

voidptr ZRaloc(OldBlk, NewSiz)
voidptr OldBlk;
SIZE_T NewSiz;
{
	return realloc(OldBlk, NewSiz);
}

DEFAULT ZRdLin(buf, buflen, fidx, length)
charptr buf;
ptrdiff_t buflen;
int fidx;
DEFAULT *length;
{
	int character;
	DEFAULT shortBuf;
	DEFAULT charsLeft;
	FILE *fp;
	char *ibuf;

	if (!TecocFileIOEnabled || !IsOpnI[fidx] || (TecocIFiles[fidx] == NULL)) {
		*length = 0;
		IsEofI[fidx] = TRUE;
		return SUCCESS;
	}
	shortBuf = (buflen > 32767) ? 32767 : (DEFAULT)buflen;
	charsLeft = shortBuf;
	fp = TecocIFiles[fidx];
	ibuf = (char *)buf;
	while ((character = getc(fp)) >= 0) {
		*ibuf++ = character;
		if (character == LINEFD) {
			*length = shortBuf - charsLeft + 1;
			if ((EzFlag & EZ_UNIXNL) == 0 &&
			    TecocIFisCR[fidx] == 0) {
				buf[(*length) - 1] = CRETRN;
				buf[*length] = LINEFD;
				(*length)++;
			}
			TecocIFisCR[fidx] = 0;
			return SUCCESS;
		}
		TecocIFisCR[fidx] = (character == '\r');
		if ((character == FORMFD) && !(EzFlag & ED_FF)) {
			*length = shortBuf - charsLeft;
			FFPage = -1;
			return SUCCESS;
		}
		if (--charsLeft == ((EzFlag & EZ_UNIXNL) ? 0 : 1)) {
			*length = shortBuf;
			return SUCCESS;
		}
	}
	if (ferror(fp)) {
		*length = 0;
		ZErMsg();
		return FAILURE;
	}
	if ((*length = shortBuf - charsLeft) == 0) {
		IsEofI[fidx] = TRUE;
	}
	return SUCCESS;
}

VVOID ZScrOp(OpCode)
int OpCode;
{
	(void)OpCode;
}

DEFAULT ZSetTT(TTWhat, TTVal)
DEFAULT TTWhat;
DEFAULT TTVal;
{
	(void)TTWhat;
	(void)TTVal;
	return SUCCESS;
}

DEFAULT ZSWild()
{
	int filename_length;

	if (!TecocFileIOEnabled) {
		return FAILURE;
	}
	if ((TecocWildPaths == NULL) || (TecocWildCount == 0)) {
		return FAILURE;
	}
	if (TecocWildIndex >= TecocWildCount) {
		return FILENF;
	}
	filename_length = (int)strlen(TecocWildPaths[TecocWildIndex]);
	MEMMOVE(FBfBeg, TecocWildPaths[TecocWildIndex], (SIZE_T)filename_length);
	FBfPtr = FBfBeg + filename_length;
	++TecocWildIndex;
	return SUCCESS;
}

VVOID ZTrmnl()
{
	CrType = UNTERM;
	EtFlag = 0;
	EzFlag = EZ_NO_VER | EZ_INVCR;
#if VIDEO
	HtSize = 80;
	VtSize = 24;
	HldFlg = 0;
	MrkFlg = 0;
	ScroLn = 0;
	SeeAll = 0;
	TopDot = 0;
#if CURSES
	SpcMrk = 0;
	KeyPad = 0;
#endif
#endif
}

VVOID ZVrbos(ErrNum, ErMnem)
WORD ErrNum;
char *ErMnem;
{
	(void)ErrNum;
	(void)ErMnem;
}

DEFAULT ZWrBfr(OfIndx, BfrBeg, BfrEnd)
DEFAULT OfIndx;
charptr BfrBeg;
charptr BfrEnd;
{
	ptrdiff_t bufsiz;
	charptr BfrPtr;

	if (!TecocFileIOEnabled || !IsOpnO[OfIndx] ||
	    (TecocOFiles[OfIndx].ostream == NULL)) {
		return FAILURE;
	}
	if (EzFlag & EZ_UNIXNL) {
		bufsiz = BfrEnd - BfrBeg + 1;
		if ((bufsiz > 0) &&
		    (fwrite(BfrBeg, sizeof(char), (size_t)bufsiz,
			    TecocOFiles[OfIndx].ostream) != (size_t)bufsiz)) {
			ZErMsg();
			ErrMsg(ERR_UWL);
			return FAILURE;
		}
		return SUCCESS;
	}
	BfrPtr = BfrBeg;
	while (BfrPtr <= BfrEnd) {
		if (*BfrPtr == CRETRN) {
			++BfrPtr;
			if ((BfrPtr > BfrEnd) || (*BfrPtr != LINEFD)) {
				--BfrPtr;
			}
		}
		if (putc(*BfrPtr, TecocOFiles[OfIndx].ostream) == EOF) {
			ZErMsg();
			ErrMsg(ERR_UWL);
			return FAILURE;
		}
		++BfrPtr;
	}
	return SUCCESS;
}
