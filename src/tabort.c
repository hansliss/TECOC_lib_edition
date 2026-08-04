/*****************************************************************************
	TAbort()
	This function cleans up and terminates TECO-C.
*****************************************************************************/
#include "zport.h"		/* define portability identifiers */
#include "tecoc.h"		/* define general identifiers */
#include "defext.h"		/* define external global variables */
VVOID TAbort(tstat)		/* terminate TECO-C */
DEFAULT tstat;
{
	DBGFEN(2,"TAbort",NULL);
	if ((TecocAbortHandler != NULL) && (*TecocAbortHandler)(tstat)) {
		return;
	}
	ClenUp();			/* close files, memory, etc. */
	ZExit(tstat);			/* terminate with given status */
}
