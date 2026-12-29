#!/usr/bin/env bash
#
# Builds osgVerse's bundled, OSG-free input parsers as libFuzzer harnesses (3rdparty/ tinygltf, ufbx,
# tinyobjloader, tinyexr, stb_image, pmtiles + readerwriter/SafeGltfInput.cpp), plus a known-answer
# selftest with normal flags. The full OSG-based tree is not built: none of the harnessed code needs it.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS
: "${SRC:=/mayhem}"
cd "$SRC"

P=3rdparty
INC="-I$SRC/$P -I$SRC/$P/stb -I$SRC/$P/libhv/all -I$SRC/readerwriter"
OUT=${OUT:-/mayhem}
B="$SRC/build-fuzz"              # gitignored by build*/ in upstream .gitignore
mkdir -p "$B"

CFLAGS="-O1 $SANITIZER_FLAGS -fsanitize=fuzzer-no-link $DEBUG_FLAGS"
CXXFLAGS="-O1 -std=c++17 $SANITIZER_FLAGS -fsanitize=fuzzer-no-link $DEBUG_FLAGS -Wno-everything"

# Support objects (sanitized): leak-off hook, the run-once driver (as C), project C sources.
$CXX $CXXFLAGS -c mayhem/lsan_off.cc -o "$B/lsan_off.o"
$CC $CFLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$B/standalone_main.o"
$CC $CFLAGS -w -c $P/ufbx.c -o "$B/ufbx.o"
$CXX $CXXFLAGS -c readerwriter/SafeGltfInput.cpp -I readerwriter -o "$B/SafeGltfInput.o"

link() {  # link <name> <extra objs...>
  local n="$1"; shift
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$B/$n.o" "$@" "$B/lsan_off.o" $LIB_FUZZING_ENGINE -o "$OUT/$n"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$B/$n.o" "$@" "$B/lsan_off.o" "$B/standalone_main.o" -o "$OUT/$n-standalone"
}

for n in fuzz_tinygltf fuzz_3dtiles_header fuzz_tinyobj fuzz_tinyexr fuzz_pmtiles; do
  $CXX $CXXFLAGS $INC -c "mayhem/harnesses/$n.cpp" -o "$B/$n.o"
done
for n in fuzz_ufbx fuzz_stbi; do
  $CC $CFLAGS -w $INC -c "mayhem/harnesses/$n.c" -o "$B/$n.o"
done
link fuzz_tinygltf
link fuzz_3dtiles_header "$B/SafeGltfInput.o"
link fuzz_tinyobj
link fuzz_tinyexr
link fuzz_pmtiles
link fuzz_ufbx "$B/ufbx.o"
link fuzz_stbi

# --- Second group: bundled libraries that need many translation units (laszip, nanousd, shapelib, ktx). ---
compile_set() {  # compile_set <prefix> <cc|cxx> <extra flags> -- <sources...>   (objects: $B/<prefix>_<path>.o, in parallel)
  local pre="$1" lang="$2" flags="$3"; shift 4
  printf '%s\n' "$@" | xargs -P "$MAYHEM_JOBS" -I{} sh -c '
    f="$1"; o="$2/$3_$(echo "$f" | tr / _).o"
    if [ "$4" = cc ]; then '"$CC"' '"$CFLAGS"' -w $5 -c "$f" -o "$o"; else '"$CXX"' '"$CXXFLAGS"' $5 -c "$f" -o "$o"; fi' _ {} "$B" "$pre" "$lang" "$flags"
}
objs() { ls "$B/$1"_*.o; }

compile_set lz cxx "-DLASZIPDLL_EXPORTS -I$SRC/$P -I$SRC/$P/laszip" -- $(ls $P/laszip/*.cpp)
compile_set nu cxx "-I$SRC/$P/nanousd/include -I$SRC/$P/nanousd/src" -- $(ls $P/nanousd/src/*.cpp)
compile_set sh cc "-I$SRC/$P" -- $(ls $P/shapelib/*.c)
KTXI="-I$SRC/$P -I$SRC/$P/ktx -I$SRC/$P/ktx/basisu -I$SRC/$P/ktx/basisu/zstd -I$SRC/$P/ktx/dfdutils -I$SRC/$P/ktx/dfdutils/KHR"
KTXD="-DKHRONOS_STATIC -DLIBKTX -DKTX_FEATURE_KTX1 -DKTX_FEATURE_WRITE=1 -DKTX_OMIT_VULKAN=1 -DBASISD_SUPPORT_KTX2_ZSTD=0 -DBASISD_SUPPORT_KTX2=1 -DBASISU_SUPPORT_OPENCL=0"
compile_set kc cc "-fno-sanitize=function $KTXI $KTXD" -- $P/ktx/basisu/zstd/zstd.c $(ls $P/ktx/dfdutils/{colourspaces,createdfd,interpretdfd,printdfd,queries,vk2dfd}.c) \
  $P/ktx/checkheader.c $P/ktx/filestream.c $P/ktx/hashlist.c $P/ktx/info.c $P/ktx/memstream.c $P/ktx/strings.c $P/ktx/swap.c \
  $P/ktx/writer1.c $P/ktx/writer2.c $P/ktx/texture.c $P/ktx/texture1.c $P/ktx/texture2.c $P/ktx/vkformat_check.c $P/ktx/vkformat_str.c
compile_set kx cxx "-fno-sanitize=function $KTXI $KTXD" -- $P/ktx/basisu/transcoder/basisu_transcoder.cpp $P/ktx/basis_transcode.cpp $P/ktx/etcdec.cxx $P/ktx/etcunpack.cxx

for n in fuzz_laszip fuzz_shapelib fuzz_dbf fuzz_nanousd_usda fuzz_nanousd_usdc; do
  $CXX $CXXFLAGS -DLASZIPDLL_EXPORTS -I$SRC/$P -I$SRC/$P/laszip -I$SRC/$P/nanousd/include -c "mayhem/harnesses/$n.cpp" -o "$B/$n.o"
done
$CXX $CXXFLAGS -fno-sanitize=function $KTXI $KTXD -c mayhem/harnesses/fuzz_ktx.cpp -o "$B/fuzz_ktx.o"
link fuzz_laszip $(objs lz)
link fuzz_shapelib $(objs sh)
link fuzz_dbf $(objs sh)
link fuzz_nanousd_usda $(objs nu)
link fuzz_nanousd_usdc $(objs nu)
link fuzz_ktx $(objs kc) $(objs kx)

# Test suite, normal flags, no sanitizers.
$CC -O1 -w $COVERAGE_FLAGS -c $P/ufbx.c -o "$B/ufbx_test.o"
$CXX -O1 -std=c++17 -Wno-everything $COVERAGE_FLAGS $INC mayhem/selftest.cpp readerwriter/SafeGltfInput.cpp mayhem/tinyexr_impl.cpp \
  "$B/ufbx_test.o" -o "$OUT/osgverse_selftest"

# Second known-answer test (laszip, shapelib, nanousd, KTX/basisu on the committed seeds), normal flags, no sanitizers.
# Library objects are rebuilt without sanitizers into $B/plain (the fuzz objects above are instrumented).
PL="$B/plain"; mkdir -p "$PL"
KTXC="$P/ktx/basisu/zstd/zstd.c $(ls $P/ktx/dfdutils/{colourspaces,createdfd,interpretdfd,printdfd,queries,vk2dfd}.c) $P/ktx/checkheader.c $P/ktx/filestream.c $P/ktx/hashlist.c $P/ktx/info.c $P/ktx/memstream.c $P/ktx/strings.c $P/ktx/swap.c $P/ktx/writer1.c $P/ktx/writer2.c $P/ktx/texture.c $P/ktx/texture1.c $P/ktx/texture2.c $P/ktx/vkformat_check.c $P/ktx/vkformat_str.c"
KTXX="$P/ktx/basisu/transcoder/basisu_transcoder.cpp $P/ktx/basis_transcode.cpp $P/ktx/etcdec.cxx $P/ktx/etcunpack.cxx"
{
  for f in $P/shapelib/*.c $KTXC; do echo "$CC -O1 -w $COVERAGE_FLAGS $KTXI $KTXD -I$SRC/$P -c $f -o $PL/$(echo "$f" | tr / _).o"; done
  for f in $P/laszip/*.cpp; do echo "$CXX -O1 -std=c++17 -w $COVERAGE_FLAGS -DLASZIPDLL_EXPORTS -I$SRC/$P -I$SRC/$P/laszip -c $f -o $PL/$(echo "$f" | tr / _).o"; done
  for f in $P/nanousd/src/*.cpp; do echo "$CXX -O1 -std=c++17 -w $COVERAGE_FLAGS -I$SRC/$P/nanousd/include -I$SRC/$P/nanousd/src -c $f -o $PL/$(echo "$f" | tr / _).o"; done
  for f in $KTXX; do echo "$CXX -O1 -std=c++17 -w $COVERAGE_FLAGS $KTXI $KTXD -c $f -o $PL/$(echo "$f" | tr / _).o"; done
} | xargs -P "$MAYHEM_JOBS" -I{} sh -c "{}"
$CXX -O1 -std=c++17 -w $COVERAGE_FLAGS -DLASZIPDLL_EXPORTS -I$SRC/$P -I$SRC/$P/laszip -I$SRC/$P/nanousd/include $KTXI $KTXD \
  mayhem/selftest_libs.cpp "$PL"/*.o -lpthread -o "$OUT/osgverse_selftest_libs"
