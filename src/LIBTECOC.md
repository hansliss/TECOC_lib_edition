libtecoc
========

`libtecoc` exposes the TECOC core as a non-interactive in-memory editing
library.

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

Test binaries:

```sh
make -f makefile.linux testlibtecoc
make -f makefile.linux testlibtecoc-regress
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

int tecoc_execute(const char *program, char *txtbuf, int buflen);

int tecoc_execute_ex(
    const char *program,
    int program_len,
    char *txtbuf,
    int buflen,
    char *outbuf,
    int outbuflen,
    struct tecoc_result *result);

void tecoc_escapify(char *buf, int buflen);
void tecoc_deescapify(char *buf, int buflen);
```

`tecoc_execute()` is a compatibility wrapper that assumes `program` is
NUL-terminated.

`tecoc_execute_ex()` is the preferred entry point.

Status codes
------------

- `TECOC_STATUS_OK`
- `TECOC_STATUS_ERROR`
- `TECOC_STATUS_BUFFER_TOO_SMALL`
- `TECOC_STATUS_BAD_ARGUMENT`

Execution model
---------------

- `txtbuf` is both input and output.
- On input, `txtbuf` must contain a NUL-terminated string within `buflen`.
- Initial dot is at the start of the supplied text.
- On success, `txtbuf` contains the edited text.
- If the edited text exceeds `buflen - 1`, the result is truncated,
  NUL-terminated, and `TECOC_STATUS_BUFFER_TOO_SMALL` is returned.
- When using `tecoc_execute_ex()`, `program` does not need to be
  NUL-terminated.

Diagnostics
-----------

`struct tecoc_result` reports:

- `status`: final library status
- `teco_error`: last TECO error code, or `ERR_XXX` if none
- `abort_status`: internal abort/exit status
- `text_length`: final text length before caller-buffer truncation
- `text_truncated`: whether `txtbuf` was truncated
- `output_length`: total generated terminal/error output length
- `output_truncated`: whether captured output was truncated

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
  not only those that are intended as TECO terminators.

Unsupported behavior
--------------------

This library is intentionally in-memory only.

- File opens, file writes, wildcard expansion, and related file operations
  fail explicitly.
- Interactive terminal input is not supported.
- The implementation is not re-entrant and not thread-safe.
- Global TECO state is reused for each call.

Minimal example
---------------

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

Regression test
---------------

Run:

```sh
./testlibtecoc-regress
```

Current regression coverage:

- insert at start, middle, end
- delete at start and middle
- search followed by insert
- file-operation failure
- text truncation
- output truncation

Shared-library example
----------------------

There is also a separate example directory at:

- `../libtecoc-shared-test`

It assumes `libtecoc` and `libtecoc.h` are installed system-wide, for example
via `make -f makefile.linux install-libtecoc`.

Build it with CMake:

```sh
cd ../libtecoc-shared-test
cmake -S . -B build
cmake --build build
./build/demo "Ihello^[" "world"
```

If you installed into a non-default prefix, point CMake and the runtime
loader at that installation as needed. For example:

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH=/opt/tecoc
LD_LIBRARY_PATH=/opt/tecoc/lib ./build/demo "Ihello^[" "world"
```

The example uses the system compiler and linker search paths and does not
reference the TECOC source tree directly.
