libtecoc
========
_Note: This is Linux-specific for now._

`libtecoc` exposes the TECOC core as a library. It currently has two APIs:

- a stateless, one-shot API for simple in-memory edits
- a stateful session API for persistent editor state and file operations

Build
-----

Static library:

```sh
make -f makefile.linux libtecoc.a
```

Shared library:

```sh
make -f makefile.linux libtecoc.so
```

This produces:

- `libtecoc.so`
- `libtecoc.so.0`
- `libtecoc.so.0.0.0` by default

To build both libraries before installing, there's a convenience target:
```sh
make -f makefile.linux libtecoc
```

Test binaries:

```sh
make -f makefile.linux testlibtecoc
make -f makefile.linux testlibtecoc-regress
make -f makefile.linux testlibtecoc-session
make -f makefile.linux testlibtecoc-session-regress
```

Install:

```sh
make -f makefile.linux install-libtecoc
```

Uninstall:

```sh
make -f makefile.linux uninstall-libtecoc
```

Install paths can be overridden in the usual way:

```sh
make -f makefile.linux install-libtecoc PREFIX=/opt/tecoc
make -f makefile.linux install-libtecoc DESTDIR=/tmp/pkgroot
```

The shared-library version can be overridden at build time:

```sh
make -f makefile.linux libtecoc.so SHLIB_MAJOR=1 SHLIB_MINOR=2 SHLIB_PATCH=3
```

Public API
----------

Header: `libtecoc.h`

```c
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
```

Status codes
------------

- `TECOC_STATUS_OK`
- `TECOC_STATUS_ERROR`
- `TECOC_STATUS_BUFFER_TOO_SMALL`
- `TECOC_STATUS_BAD_ARGUMENT`

Stateless API
-------------

`tecoc_execute()` is a compatibility wrapper that assumes `program` is
NUL-terminated.

`tecoc_execute_ex()` is the preferred stateless entry point.

Stateless execution model:

- `txtbuf` is both input and output.
- On input, `txtbuf` must contain a NUL-terminated string within `buflen`.
- Initial dot is at the start of the supplied text.
- On success, `txtbuf` contains the edited text.
- If the edited text exceeds `buflen - 1`, the result is truncated,
  NUL-terminated, and `TECOC_STATUS_BUFFER_TOO_SMALL` is returned.
- When using `tecoc_execute_ex()`, `program` does not need to be
  NUL-terminated.
- File-related TECO commands are intentionally disabled in this API.

Session API
-----------

The session API keeps TECO state across calls.

Preserved state includes:

- the edit buffer contents
- dot position
- q-register contents
- current input and output streams
- page-editing state such as `FFPage`
- editor mode flags and similar runtime state

Session model:

- create a session with `tecoc_session_create()`
- seed or replace the current text with `tecoc_session_set_text()`
- execute TECO programs with `tecoc_session_execute()`
- fetch the current text with `tecoc_session_get_text()`
- release resources with `tecoc_session_destroy()`

This is the API that enables practical TECO file editing behavior across
multiple calls. For example:

- `ERfile<ESC>` in one call and `Y` in a later call
- `EWfile<ESC>` in one call and `HPWEF` in a later call
- page-oriented sequences such as repeated `Y`
- wildcard lookup sequences such as `ENpattern<ESC>` followed by `EN<ESC>`

Diagnostics
-----------

`struct tecoc_result` reports:

- `status`: final library status
- `teco_error`: last TECO error code, or `ERR_XXX` if none
- `abort_status`: internal abort/exit status
- `text_length`: final text length
- `text_truncated`: whether a caller text buffer was truncated
- `output_length`: total generated terminal/error output length
- `output_truncated`: whether captured output was truncated

For stateless calls, `text_truncated` reflects truncation of `txtbuf`.

For session calls, the session owns the real text buffer, so
`text_truncated` is always 0 for `tecoc_session_execute()`. Truncation can
instead occur when `tecoc_session_get_text()` copies text into a caller
buffer.

If `outbuf` is supplied, TECO terminal and error output is copied there and
NUL-terminated.

Escape helpers
--------------

- `tecoc_escapify()` replaces every dollar sign in the scanned part of a
  buffer with ESC.
- `tecoc_deescapify()` replaces every ESC in the scanned part of a buffer
  with a dollar sign.
- Both functions stop at the first NUL byte or after `buflen` bytes.
- `tecoc_escapify()` is purely mechanical and will replace every dollar sign,
  not only those intended as TECO terminators.

Minimal stateless example
-------------------------

```c
#include <stdio.h>
#include "libtecoc.h"

int main(void)
{
    char text[128] = "world";
    char output[128];
    struct tecoc_result result;
    int status;

    status = tecoc_execute_ex(
        "Ihello\033",
        7,
        text,
        sizeof(text),
        output,
        sizeof(output),
        &result);

    printf("status=%d text=%s output=%s\n", status, text, output);
    return status != TECOC_STATUS_OK;
}
```

Minimal session example
-----------------------

```c
#include <stdio.h>
#include "libtecoc.h"

int main(void)
{
    struct tecoc_session *session;
    struct tecoc_result result;
    char text[128];
    int status;

    session = tecoc_session_create();
    if (session == NULL) {
        return 1;
    }

    tecoc_session_set_text(session, "world", 5);
    status = tecoc_session_execute(
        session,
        "Ihello\033",
        7,
        NULL,
        0,
        &result);
    tecoc_session_get_text(session, text, sizeof(text), NULL);

    printf("status=%d text=%s\n", status, text);
    tecoc_session_destroy(session);
    return status != TECOC_STATUS_OK;
}
```

Regression tests
----------------

Stateless regression runner:

```sh
./testlibtecoc-regress
```

Current stateless coverage:

- insert at start, middle, end
- delete at start and middle
- search followed by insert
- file-operation failure in stateless mode
- text truncation
- output truncation
- ESC helper round-trip

Session regression runner:

```sh
./testlibtecoc-session-regress
```

Current session coverage:

- dot persistence across separate execute calls
- q-register text persistence
- current input file persistence across `ER...Y` and later `Y`
- current output file persistence across `EW...` and later `HPWEF`
- wildcard match persistence across `ENpattern...` and later `EN<ESC>`

Manual smoke drivers
--------------------

Stateless:

```sh
./testlibtecoc "Ihello^[" "world"
```

Session:

```sh
./testlibtecoc-session "world" "Ihello^[" "I!^["
```

Shared-library example
----------------------

There is also a separate example directory at:

- `../libtecoc-shared-test`
- `../libtecoc-session-shared-test`

They assume `libtecoc` and `libtecoc.h` are installed system-wide, for
example via `make -f makefile.linux install-libtecoc`.

`../libtecoc-shared-test` demonstrates the stateless API.

`../libtecoc-session-shared-test` demonstrates the session API.

Build either one with CMake:

```sh
cd ../libtecoc-shared-test
cmake -S . -B build
cmake --build build
./build/demo "Ihello^[" "world"
```

```sh
cd ../libtecoc-session-shared-test
cmake -S . -B build
cmake --build build
./build/demo "world" "Ihello^[" "I!^["
```

If you installed into a non-default prefix, point CMake and the runtime
loader at that installation as needed. For example:

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH=/opt/tecoc
LD_LIBRARY_PATH=/opt/tecoc/lib ./build/demo "Ihello^[" "world"
```

Current gaps
------------

This is now useful, but it is not a full embeddable TECO runtime yet.

- The implementation is not re-entrant and not thread-safe.
- Multiple session objects can exist, but they must be used serially, not
  concurrently from multiple threads.
- The stateless API still disables file commands by design.
- Session cleanup follows TECOC's abort-style cleanup when a session is
  destroyed with files still open; callers should explicitly close output
  streams they want committed.
- Error recovery is best-effort. After a failing `tecoc_session_execute()`,
  the text buffer, q-registers, and primary file state are preserved, but
  transient execution frames are discarded rather than resumed interactively.
- The library still uses TECOC's global interpreter core internally, so true
  concurrent sessions would require deeper refactoring.
