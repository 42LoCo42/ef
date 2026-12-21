#include "ef.c"

void foo(void) {
	ef_breakpoint();
}

void bar(void) {
	foo();
}

int main(int argc, char** argv) {
	ef_flag_bool(bval, false, "example bool flag", 'b', "bool");
	ef_flag_int(ival, -42, "example int flag", 0, "int", "integer");
	ef_flag_uint(uval, 1337, "example uint flag", 'u');
	ef_flag_float(fval, 6.7, "example float flag", 0, "float");
	ef_flag_string(sval, "abraxas", "example string flag", 's', "string");
	ef_flag_action(action, "example action", 'a', "action");

	ef_flag_command(
		cmd, "example subcommand", "cmd",
		ef_flag_int(subi, 10, "subcommand int", 0, "subi");
		ef_flag_command(
			xyzzy, "xyzzy", "xyzzy",
		);
	);

	ef_flag_parse();
	bar();

	ef_info("bval %B", bval);
	ef_info("ival %ld", ival);
	ef_info("uval %lu", uval);
	ef_info("fval %f", fval);
	ef_info("sval %s", sval);
	ef_info("action %B", action);

	ef_info("cmd %B", cmd.run);
	if(cmd.run) {
		ef_info("xyzzy %B", xyzzy.run);
		ef_info("subi %ld", subi);
	}

	for(int i = 0; i < argc; i++) {
		ef_info("arg[%d] = [%s]", i, argv[i]);
	}
}
