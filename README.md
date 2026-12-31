# libdpx

A standalone, zero-dependency C99 library for reading and writing SMPTE ST 268-1 (DPX V2.0) Digital Picture Exchange image files.

## Features

- Pure C99 public ABI (`dpx.h`) with `extern "C"` guards for C++ compatibility
- Full SMPTE DPX V2.0 header support (File, Image Info, Image Source, Film, TV, and User-Defined data)
- Automatic Big-Endian (`SDPX`) and Little-Endian (`XPDS`) detection and serialization
- 1-bit (bilevel), 8-bit, 10-bit, 12-bit, 16-bit integer, and 32-bit `float` / 64-bit `double` pixel support
- Packing modes `0` (packed), `1` (Method A), and `2` (Method B), plus RLE compression (`DPX_ENCODING_RLE`)
- RGB, RGBA, ABGR, Luminance, and YCbCr subsampled descriptors (`100`–`103`), EOL/EOI padding, and multi-element I/O (`dpx_write_elements_io`, `dpx_read_element_io`)
- Stream-agnostic I/O: `FILE*`, file paths, memory buffers, or custom `dpx_io_t` callbacks
- CMake build system with `pkg-config` (`libdpx.pc`) support

## Attribution

Codec support for RLE compression, 32/64-bit floating-point elements, 1-bit bilevel elements, YCbCr subsampled descriptors, multi-element I/O, and user-defined header data is informed by the design of Patrick A. Palmer's open-source DPX [library](https://github.com/PatrickPalmer/dpx) (BSD-3-Clause, Copyright (c) 2009 Patrick A. Palmer).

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
