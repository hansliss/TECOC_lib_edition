#ifndef LIBTECOC_INT_H
#define LIBTECOC_INT_H

#include <stdio.h>

/*
 * This private header is included only after zport.h and tecoc.h.
 * Those TECOC headers are not safe to include twice.
 */

struct tecoc_backend_ofile {
	char ofnam[FILENAME_MAX];
	char otnam[FILENAME_MAX];
	FILE *ostream;
	BOOLEAN for_backup;
};

struct tecoc_backend_state {
	char eg_ini[FILENAME_MAX];
	char eg_lib[FILENAME_MAX];
	char eg_mem[FILENAME_MAX];
	char eg_vte[FILENAME_MAX];
	FILE *ifiles[NIFDBS];
	int if_is_cr[NIFDBS];
	struct tecoc_backend_ofile ofiles[NOFDBS];
	BOOLEAN fileio_enabled;
	char **wild_paths;
	int wild_count;
	int wild_index;
};

void tecoc_backend_state_reset(void);
void tecoc_backend_state_dispose(struct tecoc_backend_state *state);
void tecoc_backend_state_save(struct tecoc_backend_state *state);
void tecoc_backend_state_restore(const struct tecoc_backend_state *state);
void tecoc_backend_set_fileio_enabled(BOOLEAN enabled);

#endif
