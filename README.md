# libdpx

A standalone, zero-dependency C99 library for reading and writing SMPTE ST 268-1 (DPX V2.0) Digital Picture Exchange image files.

## Features

- Pure C99 public ABI (`dpx.h`) with `extern "C"` guards for C++ compatibility
- Full SMPTE DPX V2.0 header support (File, Image Info, Image Source, Film, and TV sections)
- Automatic Big-Endian (`SDPX`) and Little-Endian (`XPDS`) detection and serialization
- 8-bit, 10-bit, 12-bit, and 16-bit pixel support
- Packing modes `0` (packed), `1` (Method A), and `2` (Method B)
- Stream-agnostic I/O: `FILE*`, file paths, memory buffers, or custom `dpx_io_t` callbacks
- CMake build system with `pkg-config` (`libdpx.pc`) support

## Building & Testing

```bash
cmake -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## Quick Example

```c
#include <dpx.h>

dpx_header_t hdr;
void *pixels = NULL;
size_t size = 0;

if (dpx_read_file("frame.dpx", &hdr, &pixels, &size) == DPX_OK) {
    /* For 8-bit: uint8_t*; for 10/12/16-bit: host-endian uint16_t* */
    dpx_free(pixels);
}
```
