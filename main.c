#include "ef.c"

#include <stdarg.h>
#include <unistd.h>

#define quote(x) #x

int main(int argc, char** argv) {
	ef_flag_bool(bval, false, "example bool flag", 'b', "bool");
	ef_flag_int(ival, -42, "example int flag", 0, "int", "integer");
	ef_flag_uint(uval, 1337, "example uint flag", 'u');
	ef_flag_float(fval, 6.7, "example float flag", 0, "float");
	ef_flag_string(sval, "abraxas", "example string flag", 's', "string");

	ef_flag_parse();

	ef_info("bval %B", bval);
	ef_info("ival %ld", ival);
	ef_info("uval %lu", uval);
	ef_info("fval %f", fval);
	ef_info("sval %s", sval);
}
