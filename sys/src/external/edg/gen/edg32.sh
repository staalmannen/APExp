#!/bin/bash
# edg32.sh EDG -- makes the 32-bit (386) arms of ../src and ../lib_src again
#
#	git clone https://github.com/edgcpp/compiler EDG
#	git -C EDG checkout f0e30b65f
#	bash edg32.sh /absolute/path/of/EDG
#
# On Linux, with cmake, ninja, g++ and python3; a few minutes, nearly all of it
# the build of cpfe. What it does is the recipe of ../NOTE, for the target
# `win32', which win32.cmakedef makes into kencc's 386; the headers are APExp's
# own. edgmerge.py then puts the result beside the 64-bit text that is there.
# That text is not touched: edgmerge.py stops if it would be.
# It works in EDG/apexp, which must not exist, and deletes nothing.
set -e
E=$1; G=$(cd "$(dirname "$0")" && pwd); D=$(dirname "$G"); R=$(cd "$D/../../../.." && pwd)
[ -f "$E/src/targ_def.h" ] || { sed -n 2,6p "$0"; exit 1; }
W=$E/apexp; H=$W/h; mkdir "$W"; mkdir -p "$H" "$W/out/src" "$W/out/lib_src"

# the first kencc_targ.h: the settings that came later are in target.c only
sed '/^#define \(USE_EMPTY_STRUCT_IN_GENERATED_C\|INSTANTIATE_EXTERN_INLINE\|INSTANTIATE_INLINE_VARIABLES\|TARG_JMP_BUF_[A-Z_]*\) /d' "$D/kencc_targ.h" >"$W/kencc_targ.h"
cp "$G/win32.cmakedef" "$E/cmake/macro-conf/support/target/win32/base.cmakedef"
cd "$E"; cmake --preset linux-gcc-release -B apexp/build -DCMAKE_CXX_FLAGS="-w -include $W/kencc_targ.h" >/dev/null
ninja -C apexp/build cpfe edg_munch | tail -1
. apexp/build/environment.sh

# the headers name each other by absolute path
mkdir -p "$H/386/include" "$H/sys/include"
cp -r "$R/386/include/ape" "$H/386/include/"; cp -r "$R/sys/include/ape" "$H/sys/include/"
grep -rlE '"/(sys|386)/include/ape' "$H" | xargs -r sed -i "s#\"/\(sys\|386\)/include/ape#\"$H/\1/include/ape#"

INC="--no_standard_includes --sys_include=$H/386/include/ape --sys_include=$H/sys/include/ape --sys_include=$E/include_c++ --sys_include=$E/include_c99"
SRC="--c++14 --no_exceptions --no_rtti --instantiate=used --no_auto_instantiation
 -DBACK_END_IS_C_GEN_BE=1 -DCOMPILE_MULTIPLE_TRANSLATION_UNITS=1 -DDO_IL_LOWERING=1 -DLOWER_IFUNC=1
 -DNEED_IL_DISPLAY=1 -DRECORD_BACKING_EXPRS_WITH_IL_LOWERING=1 -DUSE_CMAKE_DEFINES
 -DHOST_HAS_FLOAT16_TYPE=0 -DUSE_QUADMATH_LIBRARY=0 -DUSE_FLOAT128_FOR_HOST_FP_VALUE=0
 -DFLOAT128_ENABLING_POSSIBLE=0 -DFLOAT80_ENABLING_POSSIBLE=0 -DFIXED_POINT_ALLOWED=0
 -DHOST_ALIGNMENT_REQUIRED=4 -DHOST_POINTER_ALIGNMENT=4 -I$E/apexp/build/src/includes -I$E/src"
LIB="--building_runtime --c++23 -DUSE_STDINT_HEADER -DSYSTEM_RUNTIME_HAS_IA64_THREAD_ATEXIT=0"
export E INC SRC LIB W
tr1() {
	d=$1; b=$2; o=$SRC; [ $d = lib_src ] && o=$LIB
	cd "$E/$d"; sh "$E/util/eccp.sh" -S --g++ --target win32 --clear_flag=use_predefined_macro_file $o $INC $b.c &&
		mv $b.int.c "$W/out/$d/$b.c" || echo "FAILED $d/$b.c"
}
export -f tr1
for d in src lib_src; do
	(cd "$D/$d"; ls -S *.c) | sed 's/\.c$//' | xargs -P$(nproc) -I{} bash -c "tr1 $d {}"
done

# what was corrected by hand in the 64-bit text (grep APExp there)
python3 "$G/edgfix.py" "$W/out/src/target.c" "$W/out/src/float_pt.c"
for d in src lib_src; do for f in "$D"/$d/*.c; do echo $d/$(basename $f); done; done |
	xargs -P$(nproc) -I{} python3 "$G/edgmerge.py" "$D/{}" "$W/out/{}" "$D/{}"
