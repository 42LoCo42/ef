#include "ef.c"

#include <unistd.h>

int main(int argc, char** argv) {
	char* cmds[] = {"false", "foo", "true"};

	size_t async = 0;

	for(size_t i = 0; i < ef_arrlen(cmds); i++) {
		ef_cmd_new(cmd, cmds[i]);
		ef_info("%B", ef_cmd_run(cmd, .async = &async));
	}

	ef_cmd_wait(async);
	return 0;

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

	ef_flag_rest("FILE");

	ef_flag_parse();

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

	ef_list_for(ef_flag_rest_list) {
		ef_info("rest[%zu] = [%s]", i, ef_flag_rest_list[i]);
	}
}
