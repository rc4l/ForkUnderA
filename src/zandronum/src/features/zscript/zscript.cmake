# [rc4l] features/zscript's sources and generated parsers, for an includer that sets ZSCRIPT_DIR and ZSCRIPT_GEN_DIR and has the lemon and re2c targets.

set(ZSCRIPT_SOURCES
	"${ZSCRIPT_DIR}/compat/compat.cpp"
	"${ZSCRIPT_DIR}/utility/sc_man.cpp"
	"${ZSCRIPT_DIR}/utility/versioninfo.cpp"
	"${ZSCRIPT_DIR}/core/classes.cpp"
	"${ZSCRIPT_DIR}/core/dictionary.cpp"
	"${ZSCRIPT_DIR}/core/dynarrays.cpp"
	"${ZSCRIPT_DIR}/core/imports.cpp"
	"${ZSCRIPT_DIR}/core/maps.cpp"
	"${ZSCRIPT_DIR}/core/objectnatives.cpp"
	"${ZSCRIPT_DIR}/core/scopebarrier.cpp"
	"${ZSCRIPT_DIR}/core/symbols.cpp"
	"${ZSCRIPT_DIR}/core/types.cpp"
	"${ZSCRIPT_DIR}/core/vmdisasm.cpp"
	"${ZSCRIPT_DIR}/frontend/ast.cpp"
	"${ZSCRIPT_DIR}/frontend/zcc_compile.cpp"
	"${ZSCRIPT_DIR}/frontend/zcc_compile_doom.cpp"
	"${ZSCRIPT_DIR}/frontend/zcc_parser.cpp"
	"${ZSCRIPT_DIR}/backend/codegen.cpp"
	"${ZSCRIPT_DIR}/backend/codegen_doom.cpp"
	"${ZSCRIPT_DIR}/backend/gamecodegen.cpp"
	"${ZSCRIPT_DIR}/backend/vmbuilder.cpp"
	"${ZSCRIPT_DIR}/vm/vmexec.cpp"
	"${ZSCRIPT_DIR}/vm/vmframe.cpp"
	"${ZSCRIPT_DIR}/vm/vmpairs.cpp"
	"${ZSCRIPT_DIR}/interface/stringformat.cpp"
	"${ZSCRIPT_DIR}/interface/vmnatives.cpp"
	"${ZSCRIPT_DIR}/interface/loader.cpp"
	"${ZSCRIPT_DIR}/interface/eval.cpp"
	"${ZSCRIPT_DIR}/interface/loadreport.cpp"
	"${ZSCRIPT_DIR}/interface/standins.cpp"
	"${ZSCRIPT_DIR}/interface/overrides.cpp"
	"${ZSCRIPT_DIR}/interface/eventslots.cpp"
	"${ZSCRIPT_DIR}/interface/scriptcall.cpp"
	"${ZSCRIPT_DIR}/interface/savefields.cpp"
	"${ZSCRIPT_DIR}/interface/fieldsjson.cpp"
	"${ZSCRIPT_DIR}/interface/netfields.cpp"
	"${ZSCRIPT_DIR}/interface/decoratecalls.cpp"
	"${ZSCRIPT_GEN_DIR}/zs_sc_man_scanner.h"
	"${ZSCRIPT_GEN_DIR}/zcc-parse.h")

# [rc4l] UZDoom's math library beside the one FUA already had, for script maths that give UZDoom's results.
set(ZSCRIPT_MATH_SOURCES
	"${ZSCRIPT_DIR}/../../math/asin.c"
	"${ZSCRIPT_DIR}/../../math/cosh.c"
	"${ZSCRIPT_DIR}/../../math/exp.c"
	"${ZSCRIPT_DIR}/../../math/log.c"
	"${ZSCRIPT_DIR}/../../math/log10.c"
	"${ZSCRIPT_DIR}/../../math/pow.c"
	"${ZSCRIPT_DIR}/../../math/powi.c"
	"${ZSCRIPT_DIR}/../../math/sin.c"
	"${ZSCRIPT_DIR}/../../math/sinh.c"
	"${ZSCRIPT_DIR}/../../math/sqrt.c"
	"${ZSCRIPT_DIR}/../../math/tan.c"
	"${ZSCRIPT_DIR}/../../math/tanh.c"
	"${ZSCRIPT_DIR}/../../math/fastsin.cpp")

file(MAKE_DIRECTORY "${ZSCRIPT_GEN_DIR}")
add_custom_command(OUTPUT "${ZSCRIPT_GEN_DIR}/zs_sc_man_scanner.h"
	COMMAND re2c --no-generation-date -s -o "${ZSCRIPT_GEN_DIR}/zs_sc_man_scanner.h" "${ZSCRIPT_DIR}/utility/sc_man_scanner.re"
	DEPENDS re2c "${ZSCRIPT_DIR}/utility/sc_man_scanner.re")
add_custom_command(OUTPUT "${ZSCRIPT_GEN_DIR}/zcc-parse.c" "${ZSCRIPT_GEN_DIR}/zcc-parse.h"
	COMMAND ${CMAKE_COMMAND} -E copy_if_different "${ZSCRIPT_DIR}/frontend/zcc-parse.lemon" "${ZSCRIPT_GEN_DIR}/zcc-parse.lemon"
	COMMAND lemon zcc-parse.lemon
	WORKING_DIRECTORY "${ZSCRIPT_GEN_DIR}"
	DEPENDS lemon "${ZSCRIPT_DIR}/frontend/zcc-parse.lemon")
set_source_files_properties("${ZSCRIPT_DIR}/utility/sc_man.cpp" PROPERTIES OBJECT_DEPENDS "${ZSCRIPT_GEN_DIR}/zs_sc_man_scanner.h")
set_source_files_properties("${ZSCRIPT_DIR}/frontend/zcc_parser.cpp" PROPERTIES OBJECT_DEPENDS "${ZSCRIPT_GEN_DIR}/zcc-parse.c")
