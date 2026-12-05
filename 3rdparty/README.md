# Ogg/Vorbis source

The audio commentary decoder reuses the Xiphophorus BSD-licensed reference implementation. Sources and notices are preserved from the official releases:

- [libogg 1.0rc2](https://downloads.xiph.org/releases/ogg/libogg-1.0rc2.tar.gz), SHA-256 `c5f5924f25402a59a2586c3d037d3e79dae97de30531b8dd8b8b4abc20d5f036`.
- [libvorbis 1.0rc2](https://downloads.xiph.org/releases/vorbis/libvorbis-1.0rc2.tar.gz), SHA-256 `bc9ddf648ae79ef65cff6199f998e65fd8c8f9dbe92e96731cb52ec2cfcbe5ce`.

This subset contains the core library compilation units and their headers, with upstream license files. Command-line examples, packaging files, encoder preset books, libvorbisenc and libvorbisfile are omitted. No upstream source code was changed. `iir.c` and `lookup.c` are also included by other upstream units for inlining, as in the original build.

The selected source produces many relocation-masked matches to the retail decoder with VC6 SP5. This establishes the library family and compatible source; it does not establish the exact original release, compiler flags, or byte identity for every upstream function. See [decoder identification](../docs/work-xiph-decoder.md).

# pl_mpeg (movies on non-Windows hosts)

`pl_mpeg/pl_mpeg.h` is [pl_mpeg](https://github.com/phoboslab/pl_mpeg) by Dominic Szablewski, MIT licence (notice in the file's header), unchanged, from commit `c871f2be022ece7ef4f64230b4fb8e1fb9eb6023` (2025-12-30), SHA-256 `3a8cb30c83c2a1147719c30fe0c8b93da2987aa43140077c575b39aaa75fc2c9`. It decodes the game's MPEG-1 movies (system stream, MPEG-1 video, Layer II audio) for the portable movie player; see [movie port](../docs/movie-port.md). Windows builds keep using DirectShow and never compile it.
