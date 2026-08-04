#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "zport.h"
#include "tecoc.h"
#include "defext.h"
#include "dchars.h"
#include "dscren.h"

extern DEFAULT tecoc_backend_abort(DEFAULT tstat);
extern void tecoc_backend_append_output(charptr buffer, SIZE_T length);

static char TecocEgIni[FILENAME_MAX];
static char TecocEgLib[FILENAME_MAX];
static char TecocEgMem[FILENAME_MAX];
static char TecocEgVte[FILENAME_MAX];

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
	IsOpnI[IfIndx] = FALSE;
	IsEofI[IfIndx] = TRUE;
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
	IsOpnO[OfIndx] = FALSE;
}

VVOID ZOClos(OfIndx)
DEFAULT OfIndx;
{
	IsOpnO[OfIndx] = FALSE;
}

DEFAULT ZOpInp(IfIndx, EIFile, RepFNF)
DEFAULT IfIndx;
BOOLEAN EIFile;
BOOLEAN RepFNF;
{
	(void)IfIndx;
	(void)EIFile;
	(void)RepFNF;
	return FAILURE;
}

DEFAULT ZOpOut(OfIndx, RepErr, Backup)
DEFAULT OfIndx;
BOOLEAN RepErr;
BOOLEAN Backup;
{
	(void)OfIndx;
	(void)RepErr;
	(void)Backup;
	return FAILURE;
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
	return FAILURE;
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
	(void)buf;
	(void)buflen;
	*length = 0;
	IsEofI[fidx] = TRUE;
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
	return FAILURE;
}

VVOID ZTrmnl()
{
	CrType = UNTERM;
	EtFlag = 0;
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
	(void)OfIndx;
	(void)BfrBeg;
	(void)BfrEnd;
	return FAILURE;
}
